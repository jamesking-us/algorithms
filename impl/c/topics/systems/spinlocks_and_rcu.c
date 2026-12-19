// Spinlocks and read-copy-update, with threads interleaved one shared-memory step at a time by a
// scripted schedule.
//
// - Test-and-set: a thread atomically sets a flag and looks at the old value; 0 means it got the lock.
//   Whoever happens to try first after a release wins, so a thread can starve.
// - Ticket lock: a thread takes the next number and waits until "now serving" reaches it: first come,
//   first served.
// - MCS lock: a thread appends its own node to a queue with one atomic swap of the tail and spins on a
//   flag in its own node; the holder hands the lock on by clearing its successor's flag.
// - Read-copy-update: readers take no lock at all. A writer copies the data, changes the copy, publishes
//   it with one pointer store, and frees the old version only after every reader that might still be
//   using it has finished (the grace period).
#include "algoviz/topic.h"

enum { DOING, ACQUIRED, SPINS, EXTRA };  // columns of the threads table
enum { MAX_STEPS = 600 };  // the scheduler stops here whatever happens

typedef struct {
  const char *phase;
  int done;  // acquisitions (or reads, or updates) finished
  int spins;
  int left;  // steps left in the critical section, or in the read
  int ticket;
  AvNode *node;  // its MCS queue node, or the version a reader holds
  AvNode *predecessor;
  const char *shown;
} Thread;

static bool is(const char *a, const char *b) { return strcmp(a, b) == 0; }

// What every mechanism shares: the threads, their table, and the scheduler; then each mechanism's own state.
typedef struct {
  AvTracer *t;
  int rounds;
  int critical;
  const char **names;
  int count;
  Thread *threads;
  AvGrid *table;
  int now;  // steps taken
  AvPlot *chart;  // may be NULL
  bool is_rcu;
  // The locks.
  const char *kind;
  int flag;  // test-and-set: 1 while the lock is held
  int next_ticket;
  int serving;
  AvNode *tail;  // MCS: the last node in the queue
  AvNodes *queue;
  // Read-copy-update.
  bool grace;
  AvNodes *versions;
  int made;
  AvNode *current;
  AvNode *old;
  AvNode *copy;
  AvInts freed;        // the versions freed, by node number
  AvInts waiting_for;  // readers that may still hold the old version
  bool *reading;
  bool explained;  // the grace period has been explained once
} Machine;

static void init_machine(Machine *m, const AvJson *input, const char **names, int count, const char *const *columns,
                         int ncolumns, AvTracer *t) {
  m->t = t;
  m->rounds = (int)av_get_int(input, "rounds");
  m->critical = (int)av_get_int(input, "critical");
  m->names = names;
  m->count = count;
  m->threads = AV_NEW(Thread, count > 0 ? count : 1);
  for (int i = 0; i < count; i++) {
    m->threads[i].phase = "start";
    m->threads[i].shown = "";
  }
  m->table = av_table(t, "threads", names, count, columns, ncolumns);
  for (int i = 0; i < count; i++) {
    av_grid_set(m->table, i, ACQUIRED, 0);
    av_grid_set(m->table, i, SPINS, 0);
  }
}

// Say what thread i is doing, if that has changed.
static void show(Machine *m, int i, const char *text, const char *state) {
  Thread *th = &m->threads[i];
  if (!is(th->shown, text)) {
    th->shown = text;
    av_grid_set_text(m->table, i, DOING, text);
    av_grid_mark(m->table, i, DOING, state);
  }
}

static void spin(Machine *m, int i) {
  Thread *th = &m->threads[i];
  th->spins++;
  av_grid_set(m->table, i, SPINS, th->spins);
}

// Thread i is in its critical section.
static void enter(Machine *m, int i) {
  Thread *th = &m->threads[i];
  th->phase = "critical";
  th->left = m->critical;
  show(m, i, "holding", "path");
}

static void finish_round(Machine *m, int i) {
  Thread *th = &m->threads[i];
  th->done++;
  av_grid_set(m->table, i, ACQUIRED, th->done);
  if (m->chart != NULL) av_plot_add(m->chart, m->names[i], m->now, th->done);
  if (th->done == m->rounds) {
    th->phase = "finished";
    show(m, i, "done", "done");
  } else {
    th->phase = "start";
    show(m, i, "outside", "idle");
  }
}

static bool finished(const Machine *m) {
  for (int i = 0; i < m->count; i++) {
    if (!is(m->threads[i].phase, "finished")) return false;
  }
  return true;
}

// -- the spinlocks: each thread takes the lock `rounds` times ------------------------------------

static void init_lock(Machine *m, const AvJson *input, AvTracer *t) {
  const int count = (int)av_get_int(input, "threads");
  const char **names = AV_NEW(const char *, count > 0 ? count : 1);
  for (int i = 0; i < count; i++) names[i] = av_format("T%d", i);
  const char *kind = av_get_str(input, "mechanism");
  const char *columns[] = {"doing", "acquired", "spins", "ticket"};
  init_machine(m, input, names, count, columns, is(kind, "ticket") ? 4 : 3, t);
  m->kind = kind;
  m->chart = av_plot_with(t, "times acquired", names, count, "step", "acquisitions",
                          ((AvPlotOptions){.steps = names, .step_count = count}));
  for (int i = 0; i < count; i++) av_plot_add(m->chart, names[i], 0, 0);
  if (is(kind, "tas")) {
    av_set(t, "lock", av_int(0));
  } else if (is(kind, "ticket")) {
    av_set(t, "next ticket", av_int(0));
    av_set(t, "now serving", av_int(0));
  } else {
    m->queue = av_nodes(t, "queue", "list");
  }
}

// One atomic test-and-set: write 1 into the flag and look at what was there.
static void test_and_set(Machine *m, int i) {
  const int old = m->flag;
  m->flag = 1;
  if (old == 0) {
    av_set(m->t, "lock", av_int(1));
    enter(m, i);
  } else {
    spin(m, i);
    show(m, i, "waiting", "frontier");
  }
}

static void ticket(Machine *m, int i) {
  Thread *th = &m->threads[i];
  if (is(th->phase, "start")) {  // one atomic fetch-and-add
    th->ticket = m->next_ticket;
    m->next_ticket++;
    av_set(m->t, "next ticket", av_int(m->next_ticket));
    av_grid_set(m->table, i, EXTRA, th->ticket);
    th->phase = "waiting";
    show(m, i, "waiting", "frontier");
  } else if (m->serving == th->ticket) {
    enter(m, i);
  } else {
    spin(m, i);
  }
}

static void mcs(Machine *m, int i) {
  Thread *th = &m->threads[i];
  if (is(th->phase, "start")) {  // one atomic swap: the tail becomes this thread's node
    th->node = av_nodes_create_label(m->queue, 1, m->names[i]);
    th->predecessor = m->tail;
    m->tail = th->node;
    av_nodes_pointer(m->queue, "tail", m->tail);
    if (th->predecessor == NULL) {
      av_node_set_value(th->node, 0);
      av_node_mark(th->node, "path");
      enter(m, i);
    } else {
      th->phase = "linking";
      show(m, i, "linking", "frontier");
    }
  } else if (is(th->phase, "linking")) {
    av_node_set_next(th->predecessor, th->node);
    th->phase = "waiting";
    show(m, i, "waiting", "frontier");
  } else if (av_node_value(th->node) == 0) {  // a read of its own node only
    av_node_mark(th->node, "path");
    enter(m, i);
  } else {
    spin(m, i);
  }
}

static void release(Machine *m, int i) {
  Thread *th = &m->threads[i];
  if (is(m->kind, "tas")) {
    m->flag = 0;
    av_set(m->t, "lock", av_int(0));
  } else if (is(m->kind, "ticket")) {
    m->serving++;
    av_set(m->t, "now serving", av_int(m->serving));
  } else {
    AvNode *node = th->node;
    if (av_node_next(node) == NULL) {
      if (m->tail == node) {  // compare-and-swap the tail from this node to nil: nobody is waiting
        m->tail = NULL;
        av_nodes_drop(m->queue, "tail");
        av_nodes_free(m->queue, node);
      } else if (is(th->phase, "release")) {  // someone has swapped the tail but not linked yet
        th->phase = "handing over";
        show(m, i, "handoff", "frontier");
        const char *name = m->names[i];
        av_notef(m->t,
                 "%s finds no successor linked, but the tail is no longer its node: a thread is between its swap and "
                 "its link. %s must wait for it",
                 name, name);
        return;
      } else {
        spin(m, i);
        return;
      }
    } else {
      av_node_set_value(av_node_next(node), 0);  // hand the lock straight to the next thread in the queue
      av_nodes_free(m->queue, node);
    }
    th->node = NULL;
  }
  finish_round(m, i);
}

static void lock_step(Machine *m, int i) {
  Thread *th = &m->threads[i];
  if (is(th->phase, "critical")) {
    th->left--;
    if (th->left == 0) th->phase = "release";
  } else if (is(th->phase, "release") || is(th->phase, "handing over")) {
    release(m, i);
  } else if (is(m->kind, "tas")) {
    test_and_set(m, i);
  } else if (is(m->kind, "ticket")) {
    ticket(m, i);
  } else {
    mcs(m, i);
  }
}

// -- read-copy-update: one writer (thread 0) and some readers sharing a pointer to the current version --

static void init_rcu(Machine *m, const AvJson *input, AvTracer *t) {
  const int count = (int)av_get_int(input, "threads");
  const char **names = AV_NEW(const char *, count > 0 ? count : 1);
  names[0] = "writer";
  for (int k = 1; k < count; k++) names[k] = av_format("reader %d", k);
  const char *columns[] = {"doing", "finished", "spins", "sees"};
  init_machine(m, input, names, count < 1 ? 1 : count, columns, 4, t);
  m->is_rcu = true;
  m->grace = av_get_bool(input, "grace");
  m->versions = av_nodes(t, "versions", "list");
  m->made = 1;
  m->reading = AV_NEW(bool, m->count);
  m->current = av_nodes_create_label(m->versions, 1, "v1");
  av_nodes_pointer(m->versions, "current", m->current);
}

static const char *label(const AvNode *node) { return av_format("v%d", av_node_id(node) + 1); }

static bool is_freed(const Machine *m, const AvNode *node) { return av_ints_contains(&m->freed, av_node_id(node)); }

static const char *readers_of(const Machine *m) {
  const char *text = "";
  for (int k = 0; k < m->waiting_for.len; k++) {
    text = av_format("%s%s%s", text, k > 0 ? ", " : "", m->names[m->waiting_for.items[k]]);
  }
  return text;
}

static const char *waited(const Machine *m) {
  if (m->waiting_for.len == 0) return "over";
  return av_format("waiting for %s", readers_of(m));
}

static void read_version(Machine *m, int i) {
  Thread *th = &m->threads[i];
  const char *name = m->names[i];
  if (is(th->phase, "start")) {  // enter a read-side section and load the pointer: no lock, no write
    m->reading[i] = true;
    th->node = m->current;
    av_nodes_pointer(m->versions, name, th->node);
    av_grid_set_text(m->table, i, EXTRA, label(th->node));
    th->phase = "reading";
    th->left = m->critical;
    show(m, i, "reading", "path");
  } else if (is(th->phase, "reading")) {
    if (is_freed(m, th->node)) {
      if (!is(th->shown, "unsafe")) {
        av_notef(m->t, "The writer has freed %s, which %s still holds: it reads memory that may already hold something else",
                 label(th->node), name);
      }
      show(m, i, "unsafe", "rejected");
    } else {
      av_node_value(th->node);  // a read of the version it holds
    }
    th->left--;
    if (th->left == 0) th->phase = "leaving";
  } else {  // leave the read-side section
    m->reading[i] = false;
    const int at = av_ints_index(&m->waiting_for, i);
    if (at >= 0) {
      av_remove(&m->waiting_for, at);
      av_set(m->t, "grace period", av_str(waited(m)));
    }
    av_nodes_drop(m->versions, name);
    av_grid_clear(m->table, i, EXTRA);
    finish_round(m, i);
  }
}

static void write_version(Machine *m, int i) {
  Thread *th = &m->threads[i];
  if (is(th->phase, "start")) {  // copy the current version into new memory
    m->made++;
    const int value = av_node_value(m->current);
    m->copy = av_nodes_create_label(m->versions, value, av_format("v%d", m->made));
    show(m, i, "copying", "frontier");
    th->phase = "update";
  } else if (is(th->phase, "update")) {  // change the private copy: no reader can see it yet
    av_node_set_value(m->copy, av_node_peek(m->copy) + 1);
    show(m, i, "editing", "frontier");
    th->phase = "publish";
  } else if (is(th->phase, "publish")) {  // one pointer store makes the copy current
    m->old = m->current;
    m->current = m->copy;
    av_nodes_pointer(m->versions, "current", m->current);
    m->waiting_for.len = 0;
    for (int k = 1; k < m->count; k++) {
      if (m->reading[k]) av_push(&m->waiting_for, k);
    }
    if (m->grace) {
      if (m->waiting_for.len > 0 && !m->explained) {
        av_notef(m->t,
                 "%s is published: readers from now on see it. Readers already inside may hold %s, so it must stay "
                 "until each of them has left",
                 label(m->current), label(m->old));
      }
      av_set(m->t, "grace period", av_str(waited(m)));
      th->phase = "waiting";
      show(m, i, "waiting", "frontier");
    } else {
      th->phase = "free";
      show(m, i, "freeing", "rejected");
    }
  } else if (is(th->phase, "waiting")) {
    if (m->waiting_for.len > 0) {
      spin(m, i);
    } else {
      if (!m->explained) {
        m->explained = true;
        av_notef(m->t,
                 "Every reader that could have seen %s has left: the grace period is over and nobody can reach %s any "
                 "more",
                 label(m->old), label(m->old));
      }
      th->phase = "free";
      show(m, i, "freeing", "frontier");
    }
  } else {  // free the old version
    if (m->waiting_for.len > 0) {
      av_notef(m->t, "The writer frees %s while %s may still be reading it", label(m->old), readers_of(m));
    }
    av_push(&m->freed, av_node_id(m->old));
    av_nodes_free(m->versions, m->old);
    m->old = NULL;
    av_set(m->t, "grace period", av_null());
    finish_round(m, i);
  }
}

static void step(Machine *m, int i) {
  if (!m->is_rcu) {
    lock_step(m, i);
  } else if (i == 0) {
    write_version(m, i);
  } else {
    read_version(m, i);
  }
}

// Run the scripted steps, then let the threads take turns until all are finished.
static void simulate(Machine *m, const char *schedule) {
  int turn = 0;
  const int scripted = (int)strlen(schedule);
  const int count = m->count;
  while (m->now < MAX_STEPS && !finished(m)) {
    int i;
    if (m->now < scripted) {
      i = schedule[m->now] - '0';
    } else {
      i = turn % count;
      turn++;
    }
    m->now++;
    if (i < count && !is(m->threads[i].phase, "finished")) step(m, i);
  }
}

// The last point of each thread's line in the chart, and the closing note.
static void conclude(Machine *m) {
  for (int i = 0; i < m->count; i++) {
    if (m->chart != NULL) av_plot_add(m->chart, m->names[i], m->now, m->threads[i].done);
  }
  const char *spins = "";
  for (int i = 0; i < m->count; i++) {
    spins = av_format("%s%s%s %d", spins, i > 0 ? ", " : "", m->names[i], m->threads[i].spins);
  }
  av_notef(m->t, "Finished after %d steps. Steps spent spinning: %s", m->now, spins);
}

static void run(const AvJson *input, AvTracer *t) {
  Machine *machine = AV_NEW(Machine, 1);
  if (is(av_get_str(input, "mechanism"), "rcu")) {
    av_legend(t, "path", "Reading");
    av_legend(t, "frontier", "Writing");
    av_legend(t, "rejected", "Unsafe");
    av_legend(t, "done", "Finished");
    init_rcu(machine, input, t);
  } else {
    av_legend(t, "path", "Holds the lock");
    av_legend(t, "frontier", "Waiting");
    av_legend(t, "done", "Finished");
    init_lock(machine, input, t);
  }
  simulate(machine, av_get_str(input, "schedule"));
  conclude(machine);
}

ALGOVIZ_TOPIC("systems/spinlocks-and-rcu", run);

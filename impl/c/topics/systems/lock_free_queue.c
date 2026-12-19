// Lock-free queue (Michael and Scott): a linked list with a dummy node at the front, changed only
// by compare-and-swap. A thread reads the shared pointers into locals, decides what the next state
// should be, and installs it with one compare-and-swap that succeeds only if the pointer still has
// the value the thread read; otherwise it reads again. An enqueue takes two steps (link the node,
// then move the tail), so any thread that finds the tail lagging moves it forward itself.
//
// The same file runs a lock-free stack with a free list, to show the ABA problem: a compare-and-swap
// cannot tell "unchanged" from "changed and changed back", unless a version counter is compared too.
//
// The threads are interleaved one shared-memory step at a time by a scripted schedule.
#include "algoviz/topic.h"

enum { OP = 0 };  // the first column of the threads table: what the thread is doing
enum { HEAD = 1, TAIL, NEXT, CAS_NEXT, CAS_TAIL, CAS_HEAD };  // the queue's steps, and their columns
static const char *const queue_columns[] = {"op", "head", "tail", "next", "CAS next", "CAS tail", "CAS head"};
enum { TOP = 1, AFTER, CAS_TOP, VERSION };  // the stack's steps, and their columns
static const char *const stack_columns[] = {"op", "top", "next", "CAS top", "version"};
enum { MAX_STEPS = 400 };  // the scheduler stops here whatever happens

typedef struct {
  const char *kind;
  int value;
} Op;

// One thread: its list of operations, where it is in the current one, and its local variables.
typedef struct {
  Op *ops;
  int nops;
  int at;          // the operation it is on
  int pc;          // the column of its next step; -1 between operations
  AvNode *node;    // the node it is adding
  AvNode *first;   // its snapshot of head (queue) or top (stack)
  AvNode *tail;
  AvNode *next;
  int version;
  bool linked;     // an enqueue has linked its node and only has the tail left to move
  bool stale;      // a compare-and-swap failed: the snapshot is to be thrown away and read again
  int failed_at;   // the column of that compare-and-swap
  AvInts shown;    // the columns of its row that hold a snapshot or a result
} Thread;

static bool finished(const Thread *th) { return th->at == th->nops; }

typedef AV_VEC(AvNode *) NodeList;

// What the queue and the stack share: the threads, their table, and the scheduler; then each one's own state.
typedef struct {
  AvTracer *t;
  Thread *threads;
  int count;
  AvGrid *table;
  AvStrs label;  // by node number
  AvInts results;
  int failed;  // compare-and-swaps that failed
  int running;
  bool is_queue;
  AvNodes *nodes;
  AvList *taken;
  // The queue.
  AvNode *head;
  AvNode *tail;
  // The stack.
  bool versioned;
  AvInts value;       // by node number
  NodeList free_list;
  AvNode *top;
  int changes;  // successful compare-and-swaps of top: the version counter, when one is used
} Machine;

static void init_machine(Machine *m, const char *const *columns, int ncolumns, const AvJson *threads, AvTracer *t) {
  m->t = t;
  m->count = av_len(threads);
  m->threads = AV_NEW(Thread, m->count > 0 ? m->count : 1);
  for (int i = 0; i < m->count; i++) {
    const AvJson *ops = av_at(threads, i);
    Thread *th = &m->threads[i];
    th->nops = av_len(ops);
    th->ops = AV_NEW(Op, th->nops > 0 ? th->nops : 1);
    for (int k = 0; k < th->nops; k++) {
      const AvJson *op = av_at(ops, k);
      th->ops[k].kind = av_at_str(op, 0);
      if (av_len(op) > 1) th->ops[k].value = (int)av_at_int(op, 1);
    }
    th->pc = -1;
    th->failed_at = -1;
  }
  const char **names = AV_NEW(const char *, m->count > 0 ? m->count : 1);
  for (int i = 0; i < m->count; i++) names[i] = av_format("T%d", i);
  m->table = av_table(t, "threads", names, m->count, columns, ncolumns);
  m->running = -1;
}

static const char *joined(const AvInts *values) {
  const char *text = "";
  for (int k = 0; k < values->len; k++) text = av_format("%s%s%d", text, k > 0 ? " " : "", values->items[k]);
  return text;
}

static const char *name(const Machine *m, const AvNode *node) {
  return node == NULL ? "nil" : m->label.items[av_node_id(node)];
}

// Write a snapshot or a result into thread i's row.
static void show(Machine *m, int i, int column, const char *text) {
  av_grid_set_text(m->table, i, column, text);
  av_push(&m->threads[i].shown, column);
}

// Move thread i to its next step. A failed compare-and-swap stays marked until the row is wiped.
static void go(Machine *m, int i, int column) {
  Thread *th = &m->threads[i];
  if (th->pc >= 0) {
    av_grid_mark(m->table, i, th->pc, th->pc == th->failed_at ? "target" : "idle");
  }
  th->pc = column;
  if (column >= 0) {
    av_grid_mark(m->table, i, column, "active");
  }
}

// Forget thread i's snapshot: it is about to read everything again.
static void wipe(Machine *m, int i) {
  Thread *th = &m->threads[i];
  for (int k = 0; k < th->shown.len; k++) {
    av_grid_clear(m->table, i, th->shown.items[k]);
  }
  if (th->failed_at >= 0) {
    av_grid_mark(m->table, i, th->failed_at, th->failed_at == th->pc ? "active" : "idle");
  }
  th->shown.len = 0;
  th->failed_at = -1;
  th->stale = false;
}

static void fail(Machine *m, int i, int column, const char *why) {
  show(m, i, column, "fail");
  m->threads[i].failed_at = column;
  m->failed++;
  av_set(m->t, "failed compare-and-swaps", av_int(m->failed));
  av_notef(m->t, "T%d: %s", i, why);
}

// Send thread i back to its first step. Its row keeps the failed attempt until it runs again.
static void retry(Machine *m, int i, int column) {
  m->threads[i].stale = true;
  go(m, i, column);
}

static void finish(Machine *m, int i) {
  Thread *th = &m->threads[i];
  th->at++;
  go(m, i, -1);
  if (finished(th)) {
    av_grid_mark(m->table, i, OP, "done");
  }
}

static bool all_finished(const Machine *m) {
  for (int i = 0; i < m->count; i++) {
    if (!finished(&m->threads[i])) return false;
  }
  return true;
}

// -- the Michael and Scott queue ------------------------------------------------------------------

static AvNode *create(Machine *m, int value, const char *label) {
  AvNode *node = av_nodes_create_label(m->nodes, value, label);
  av_push(&m->label, label);
  return node;
}

static void init_queue(Machine *m, const int *initial, int n, const AvJson *threads, AvTracer *t) {
  init_machine(m, queue_columns, 7, threads, t);
  m->is_queue = true;
  m->nodes = av_nodes(t, "queue", "list");
  m->taken = av_list(t, "dequeued", NULL);
  m->head = create(m, 0, "D");  // the dummy node: the first value is in the node after head
  av_node_mark(m->head, "visited");
  m->tail = m->head;
  for (int k = 0; k < n; k++) {
    AvNode *node = create(m, initial[k], av_format("%d", initial[k]));
    av_node_set_next(m->tail, node);
    m->tail = node;
  }
  av_nodes_pointer(m->nodes, "head", m->head);
  av_nodes_pointer(m->nodes, "tail", m->tail);
}

// The values in the queue, front first, untraced.
static AvInts queue_contents(const Machine *m) {
  AvInts values = {0};
  for (const AvNode *node = av_node_next(m->head); node != NULL; node = av_node_next(node)) {
    av_push(&values, av_node_peek(node));
  }
  return values;
}

static void queue_begin(Machine *m, int i) {
  Thread *th = &m->threads[i];
  const Op *op = &th->ops[th->at];
  av_grid_set_text(m->table, i, OP, op->kind);
  th->linked = false;
  if (strcmp(op->kind, "enq") == 0) {
    th->node = create(m, op->value, av_format("%d", op->value));  // private until it is linked
    go(m, i, TAIL);
  } else {
    go(m, i, HEAD);
  }
}

// Thread i takes its next step: one read or one compare-and-swap of shared memory.
static void queue_step(Machine *m, int i) {
  Thread *th = &m->threads[i];
  const bool enqueue = strcmp(th->ops[th->at].kind, "enq") == 0;
  if (th->pc == HEAD) {
    th->first = m->head;
    show(m, i, HEAD, name(m, th->first));
    go(m, i, TAIL);
  } else if (th->pc == TAIL) {
    th->tail = m->tail;
    show(m, i, TAIL, name(m, th->tail));
    go(m, i, NEXT);
  } else if (th->pc == NEXT) {
    th->next = enqueue ? av_node_next(th->tail) : av_node_next(th->first);
    show(m, i, NEXT, name(m, th->next));
    if (enqueue) {
      if (th->next == NULL) {
        go(m, i, CAS_NEXT);
      } else {
        av_notef(m->t, "T%d: a node already follows the tail it read, so the tail is lagging. Help it forward first", i);
        go(m, i, CAS_TAIL);
      }
    } else if (th->first != th->tail) {
      go(m, i, CAS_HEAD);
    } else if (th->next == NULL) {
      av_notef(m->t, "T%d: head and tail are the same node and nothing follows it: the queue is empty", i);
      finish(m, i);
    } else {
      av_notef(m->t,
               "T%d: head and tail are the same node, yet a node follows it: the tail is lagging. Help it forward first",
               i);
      go(m, i, CAS_TAIL);
    }
  } else if (th->pc == CAS_NEXT) {  // link the new node after the tail this thread read, if nothing follows it yet
    if (av_node_next(th->tail) == NULL) {
      av_node_set_next(th->tail, th->node);
      show(m, i, CAS_NEXT, "ok");
      th->linked = true;
      go(m, i, CAS_TAIL);
    } else {
      fail(m, i, CAS_NEXT,
           av_format("%s.next is no longer nil: another thread linked its node first. Read again", name(m, th->tail)));
      retry(m, i, TAIL);
    }
  } else if (th->pc == CAS_TAIL) {  // move the shared tail on, if it is still the node this thread read
    AvNode *target = th->linked ? th->node : th->next;
    if (m->tail == th->tail) {
      m->tail = target;
      av_nodes_pointer(m->nodes, "tail", target);
      show(m, i, CAS_TAIL, "ok");
    } else if (th->linked) {
      fail(m, i, CAS_TAIL, "the tail has moved already: another thread helped. Nothing is left to do");
    } else {
      fail(m, i, CAS_TAIL, "the tail has moved already. Read again");
    }
    if (th->linked) {
      finish(m, i);
    } else {
      retry(m, i, enqueue ? TAIL : HEAD);
    }
  } else {  // CAS_HEAD: move the shared head on, if it is still the node this thread read
    if (m->head == th->first) {
      AvNode *old = m->head;
      m->head = th->next;
      av_nodes_pointer(m->nodes, "head", m->head);
      const int value = av_node_value(m->head);
      av_node_mark(m->head, "visited");  // the node whose value was taken is the new dummy
      av_nodes_free(m->nodes, old);
      av_list_append(m->taken, value);
      av_push(&m->results, value);
      show(m, i, CAS_HEAD, "ok");
      finish(m, i);
    } else {
      fail(m, i, CAS_HEAD, "the head has moved: another thread took that value. Read again");
      retry(m, i, HEAD);
    }
  }
}

// -- the Treiber stack, whose popped nodes go to a free list and are handed out again, oldest first --

// A node for the value: the one freed longest ago, or a new one if none is free.
static AvNode *allocate(Machine *m, int value) {
  AvNode *node;
  if (m->free_list.len > 0) {
    node = m->free_list.items[0];
    av_remove(&m->free_list, 0);
    av_node_mark(node, "idle");
    m->value.items[av_node_id(node)] = value;
  } else {
    const char *label = av_format("%c", (char)('A' + m->label.len));
    node = av_nodes_create_label(m->nodes, value, label);
    av_push(&m->label, label);
    av_push(&m->value, value);
  }
  av_node_note(node, av_format("%d", value));
  return node;
}

static void init_stack(Machine *m, const int *initial, int n, const AvJson *threads, bool versioned, AvTracer *t) {
  init_machine(m, stack_columns, versioned ? 5 : 4, threads, t);
  m->is_queue = false;
  m->versioned = versioned;
  m->nodes = av_nodes(t, "stack", "list");
  m->taken = av_list(t, "popped", NULL);
  AvNode *below = NULL;
  for (int k = 0; k < n; k++) {  // the top of the stack comes first
    AvNode *node = allocate(m, initial[k]);
    if (below == NULL) {
      m->top = node;
    } else {
      av_node_set_next(below, node);
    }
    below = node;
  }
  av_nodes_pointer(m->nodes, "top", m->top);
  if (versioned) av_set(t, "version", av_int(0));
}

// The values on the stack, top first, untraced. Follows at most as many links as there are nodes.
static AvInts stack_contents(const Machine *m) {
  AvInts values = {0};
  const AvNode *node = m->top;
  while (node != NULL && values.len < m->label.len) {
    av_push(&values, m->value.items[av_node_id(node)]);
    node = av_node_next(node);
  }
  return values;
}

// Is free memory linked into the stack?
static bool corrupt(const Machine *m) {
  const AvNode *node = m->top;
  for (int k = 0; k < m->label.len + 1; k++) {
    if (node == NULL) return false;
    for (int f = 0; f < m->free_list.len; f++) {
      if (m->free_list.items[f] == node) return true;
    }
    node = av_node_next(node);
  }
  return true;  // more links than nodes: the stack goes round in a circle
}

static void stack_begin(Machine *m, int i) {
  Thread *th = &m->threads[i];
  av_grid_set_text(m->table, i, OP, th->ops[th->at].kind);
  th->node = NULL;
  go(m, i, TOP);
}

// Thread i takes its next step: one read or one compare-and-swap of shared memory.
static void stack_step(Machine *m, int i) {
  Thread *th = &m->threads[i];
  const Op *op = &th->ops[th->at];
  const bool push = strcmp(op->kind, "push") == 0;
  if (th->pc == TOP) {
    if (push && th->node == NULL) {
      th->node = allocate(m, op->value);
    }
    th->first = m->top;
    th->version = m->changes;
    show(m, i, TOP, name(m, th->first));
    if (m->versioned) {
      show(m, i, VERSION, av_format("%d", th->version));
    }
    if (push) {
      av_node_set_next(th->node, th->first);  // its own node, not yet shared
      go(m, i, CAS_TOP);
    } else if (th->first == NULL) {
      av_notef(m->t, "T%d: top is nil: the stack is empty", i);
      finish(m, i);
    } else {
      go(m, i, AFTER);
    }
  } else if (th->pc == AFTER) {
    th->next = av_node_next(th->first);
    show(m, i, AFTER, name(m, th->next));
    go(m, i, CAS_TOP);
  } else {  // CAS_TOP: change the shared top, if it is still the node (and the version) this thread read
    const bool same_node = m->top == th->first;
    if (same_node && (th->version == m->changes || !m->versioned)) {
      if (th->version != m->changes) {
        av_notef(m->t,
                 "T%d: top is %s, as it was when T%d read it, so the compare-and-swap succeeds. But top changed %d "
                 "times in between: this is not the %s that T%d saw",
                 i, name(m, m->top), i, m->changes - th->version, name(m, m->top), i);
      }
      if (push) {
        m->top = th->node;
      } else {
        m->top = th->next;
        const int value = m->value.items[av_node_id(th->first)];
        av_list_append(m->taken, value);
        av_push(&m->results, value);
        av_push(&m->free_list, th->first);
        av_node_mark(th->first, "frontier");
      }
      m->changes++;
      av_nodes_pointer(m->nodes, "top", m->top);
      if (m->versioned) {
        av_set(m->t, "version", av_int(m->changes));
      }
      show(m, i, CAS_TOP, "ok");
      finish(m, i);
    } else {
      if (same_node) {
        fail(m, i, CAS_TOP,
             av_format("top is %s again, but the version is %d, not %d: the stack changed in between. Read again",
                       name(m, m->top), m->changes, th->version));
      } else {
        fail(m, i, CAS_TOP, "top has changed. Read again");
      }
      retry(m, i, TOP);
    }
  }
}

// Run the scripted steps, then let the threads take turns until every operation is done.
static void simulate(Machine *m, const char *schedule) {
  int steps = 0;
  int turn = 0;
  const int scripted = (int)strlen(schedule);
  const int count = m->count;
  while (steps < MAX_STEPS && !all_finished(m)) {
    int i;
    if (steps < scripted) {
      i = schedule[steps] - '0';
    } else {
      i = turn % count;
      turn++;
    }
    steps++;
    if (i >= count || finished(&m->threads[i])) continue;
    if (i != m->running) {
      m->running = i;
      av_set(m->t, "running", av_str(av_format("T%d", i)));
    }
    if (m->threads[i].pc < 0) {
      wipe(m, i);
      if (m->is_queue) {
        queue_begin(m, i);
      } else {
        stack_begin(m, i);
      }
    } else if (m->threads[i].stale) {
      wipe(m, i);
    }
    if (m->is_queue) {
      queue_step(m, i);
    } else {
      stack_step(m, i);
    }
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Next step");
  av_legend(t, "target", "Failed compare-and-swap");
  av_legend(t, "done", "Thread finished");
  const AvJson *initial_list = av_get(input, "initial");
  const int *initial = av_as_ints(initial_list);
  const int n = av_len(initial_list);
  Machine *m = AV_NEW(Machine, 1);
  if (strcmp(av_get_str(input, "structure"), "queue") == 0) {
    av_legend(t, "visited", "Dummy node");
    init_queue(m, initial, n, av_get(input, "threads"), t);
    simulate(m, av_get_str(input, "schedule"));
    const AvInts contents = queue_contents(m);
    av_set(t, "left in the queue", av_str(joined(&contents)));
  } else {
    av_legend(t, "frontier", "Free memory");
    init_stack(m, initial, n, av_get(input, "threads"), av_get_bool(input, "versioned"), t);
    simulate(m, av_get_str(input, "schedule"));
    const AvInts contents = stack_contents(m);
    av_set(t, "left on the stack", av_str(joined(&contents)));
    if (corrupt(m)) {
      av_note(t, "The stack is corrupt: top leads to free memory, which the allocator may hand out again at any time");
    }
  }
}

ALGOVIZ_TOPIC("systems/lock-free-queue", run);

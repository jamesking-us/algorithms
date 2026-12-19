// Paxos, single decree: proposers get a majority of acceptors to agree on one value, even when
// proposals compete and messages are slow. In phase 1 a proposer picks a proposal number and asks the
// acceptors to promise to ignore anything numbered lower; each promise reports the proposal the acceptor
// last accepted. With promises from a majority, in phase 2 the proposer asks them to accept its number
// with a value: the value of the highest-numbered proposal reported, or its own if none was. A value
// accepted by a majority is chosen, and every later proposal carries it.
#include "algoviz/topic.h"

typedef enum { IDLE, PREPARING, ACCEPTING, BACKING_OFF, LEARNED } Phase;  // what a proposer is doing
typedef enum { PREPARE, PROMISE, ACCEPT, ACCEPTED, REJECT } Kind;
enum { NUMBER = 0, PROMISES = 1, ACCEPTS = 2, VALUE = 3 };          // the columns of the proposers table
enum { PROMISED = 0, ACCEPTED_NUMBER = 1, ACCEPTED_VALUE = 2 };      // the columns of the acceptors table

typedef struct {
  Kind kind;
  int proposer;
  int acceptor;
  int number;  // the proposal it is about
  int value;   // the value to accept, or in a promise the value already accepted
  int other;   // in a promise, the number already accepted; in a rejection, the number promised
  int arrives;
} Message;
typedef AV_VEC(Message) Messages;

static const char *message_text(const Message *m) {
  switch (m->kind) {
    case PREPARE:
      return av_format("prepare %d", m->number);
    case PROMISE:
      return m->other > 0 ? av_format("promise %d [%d: %d]", m->number, m->other, m->value)
                          : av_format("promise %d", m->number);
    case ACCEPT:
      return av_format("accept %d: %d", m->number, m->value);
    case ACCEPTED:
      return av_format("accepted %d", m->number);
    default:
      return av_format("reject %d < %d", m->number, m->other);
  }
}

typedef struct {
  AvGraph *g;
  AvTracer *t;
  int proposers;  // nodes 0 .. proposers - 1 propose; the rest accept
  int acceptors;
  int majority;
  const int *own;             // the value each proposer would like chosen
  const int *const *delays;   // delays[p][a]: ticks a message takes between proposer p and acceptor a
  const int *retry;           // ticks a rejected proposer waits before it tries a higher number
  const int *down;            // acceptors that have crashed: messages to them are lost
  int ndown;
  int now;
  Phase *phase;
  int *number;
  int *highest_seen;  // the highest number it has heard of
  int *best;          // the highest accepted number reported in promises this round
  int *retry_at;
  Messages in_flight;  // in the order they were sent
  int chosen;          // the chosen value once a proposer has learned it; values are positive
  AvGrid *ptable;
  AvGrid *atable;
} Paxos;

static const char **labels(const AvGraph *g, int from, int count) {
  const char **out = AV_NEW(const char *, count > 0 ? count : 1);
  for (int k = 0; k < count; k++) out[k] = av_graph_label(g, from + k);
  return out;
}

static Paxos *new_paxos(AvGraph *g, AvTracer *t, const int *values, int nvalues, const int *const *delays,
                        const int *retry, const int *down, int ndown) {
  Paxos *px = AV_NEW(Paxos, 1);
  px->g = g;
  px->t = t;
  px->proposers = nvalues;
  px->acceptors = av_graph_size(g) - px->proposers;
  px->majority = px->acceptors / 2 + 1;
  px->own = values;
  px->delays = delays;
  px->retry = retry;
  px->down = down;
  px->ndown = ndown;
  px->phase = AV_NEW(Phase, nvalues);  // zeroed: IDLE
  px->number = AV_NEW(int, nvalues);
  px->highest_seen = AV_NEW(int, nvalues);
  px->best = AV_NEW(int, nvalues);
  px->retry_at = AV_NEW(int, nvalues);
  for (int p = 0; p < nvalues; p++) px->retry_at[p] = -1;
  const char *pcolumns[] = {"number", "promises", "accepts", "value"};
  px->ptable = av_table(t, "proposers", labels(g, 0, px->proposers), px->proposers, pcolumns, 4);
  // What each acceptor has promised and accepted; an empty cell reads as 0, nothing yet.
  const char *acolumns[] = {"promised", "accepted", "value"};
  px->atable = av_table(t, "acceptors", labels(g, px->proposers, px->acceptors), px->acceptors, acolumns, 3);
  for (int k = 0; k < ndown; k++) av_graph_mark_node(g, px->proposers + down[k], "pivot");
  return px;
}

static void send_message(Paxos *px, Kind kind, int p, int a, int number, int value, int other) {
  const Message m = {kind, p, a, number, value, other, px->now + px->delays[p][a]};
  av_push(&px->in_flight, m);
  av_graph_label_edge(px->g, p, px->proposers + a, message_text(&m));
}

// Label the link between p and a with the oldest message still on it, if any.
static void show_link(Paxos *px, int p, int a) {
  for (int k = 0; k < px->in_flight.len; k++) {
    const Message *m = &px->in_flight.items[k];
    if (m->proposer == p && m->acceptor == a) {
      av_graph_label_edge(px->g, p, px->proposers + a, message_text(m));
      return;
    }
  }
  av_graph_label_edge(px->g, p, px->proposers + a, NULL);
}

// Phase 1: take a number higher than any seen, and ask every acceptor for a promise.
static void prepare(Paxos *px, int p) {
  int n = p + 1;
  while (n <= px->highest_seen[p]) {
    n += px->proposers;  // proposer p owns the numbers p + 1, p + 1 + proposers, ...
  }
  px->number[p] = n;
  px->highest_seen[p] = n;
  px->phase[p] = PREPARING;
  px->best[p] = 0;
  av_grid_set(px->ptable, p, NUMBER, n);
  av_grid_set(px->ptable, p, PROMISES, 0);
  av_grid_clear(px->ptable, p, ACCEPTS);
  av_grid_clear(px->ptable, p, VALUE);
  av_graph_mark_node(px->g, p, "frontier");
  av_notef(px->t, "%s starts proposal %d: it asks the acceptors to promise to ignore any proposal numbered below %d",
           av_graph_label(px->g, p), n, n);
  for (int a = 0; a < px->acceptors; a++) {
    send_message(px, PREPARE, p, a, n, 0, 0);
  }
}

static void on_prepare(Paxos *px, const Message *m) {
  const int a = m->acceptor;
  const int promised = av_grid_get(px->atable, a, PROMISED);
  if (m->number > promised) {
    av_grid_set(px->atable, a, PROMISED, m->number);
    const int accepted = av_grid_get(px->atable, a, ACCEPTED_NUMBER);
    const int value = av_grid_get(px->atable, a, ACCEPTED_VALUE);
    if (accepted == 0) av_graph_mark_node(px->g, px->proposers + a, "visited");
    send_message(px, PROMISE, m->proposer, a, m->number, value, accepted);
  } else {
    send_message(px, REJECT, m->proposer, a, m->number, 0, promised);
  }
}

static void on_promise(Paxos *px, const Message *m) {
  const int p = m->proposer;
  if (px->phase[p] != PREPARING || m->number != px->number[p]) return;  // a late reply to a round it has left
  const int promises = av_grid_get(px->ptable, p, PROMISES) + 1;
  av_grid_set(px->ptable, p, PROMISES, promises);
  if (m->other > px->best[p]) {  // the acceptor had accepted something: remember the highest such
    px->best[p] = m->other;
    av_grid_set(px->ptable, p, VALUE, m->value);
  }
  if (promises < px->majority) return;
  // Phase 2: propose the value of the highest-numbered proposal reported, or our own.
  const char *name = av_graph_label(px->g, p);
  if (px->best[p] == 0) {
    av_grid_set(px->ptable, p, VALUE, px->own[p]);
    av_notef(px->t,
             "%s has promises from a majority, and none of them has accepted anything: it may propose its own value, %d",
             name, px->own[p]);
  } else {
    const int reported = av_grid_value(px->ptable, p, VALUE);
    av_notef(px->t,
             "%s has promises from a majority. The highest proposal they report as accepted is %d with value %d, so %s "
             "must propose %d, not a value of its own",
             name, px->best[p], reported, name, reported);
  }
  const int value = av_grid_get(px->ptable, p, VALUE);
  px->phase[p] = ACCEPTING;
  av_grid_set(px->ptable, p, ACCEPTS, 0);
  av_graph_mark_node(px->g, p, "active");
  for (int a = 0; a < px->acceptors; a++) {
    send_message(px, ACCEPT, p, a, px->number[p], value, 0);
  }
}

static void on_accept(Paxos *px, const Message *m) {
  const int a = m->acceptor;
  const int promised = av_grid_get(px->atable, a, PROMISED);
  if (m->number >= promised) {
    av_grid_set(px->atable, a, PROMISED, m->number);
    av_grid_set(px->atable, a, ACCEPTED_NUMBER, m->number);
    av_grid_set(px->atable, a, ACCEPTED_VALUE, m->value);
    av_graph_mark_node(px->g, px->proposers + a, "path");
    send_message(px, ACCEPTED, m->proposer, a, m->number, m->value, 0);
  } else {
    send_message(px, REJECT, m->proposer, a, m->number, 0, promised);
  }
}

static void on_accepted(Paxos *px, const Message *m) {
  const int p = m->proposer;
  if (px->phase[p] != ACCEPTING || m->number != px->number[p]) return;
  const int accepts = av_grid_get(px->ptable, p, ACCEPTS) + 1;
  av_grid_set(px->ptable, p, ACCEPTS, accepts);
  if (accepts == px->majority) {
    px->phase[p] = LEARNED;
    av_graph_mark_node(px->g, p, "done");
    if (px->chosen == 0) {
      px->chosen = m->value;
      av_set(px->t, "chosen", av_int(m->value));
      av_notef(px->t, "A majority has accepted proposal %d: the value %d is chosen, and every later proposal will carry it",
               m->number, m->value);
    } else {
      av_notef(px->t, "A majority has accepted proposal %d too, with the same value %d: %s learns it", m->number,
               m->value, av_graph_label(px->g, p));
    }
  }
}

static void on_reject(Paxos *px, const Message *m) {
  const int p = m->proposer;
  if (px->highest_seen[p] < m->other) px->highest_seen[p] = m->other;
  if ((px->phase[p] != PREPARING && px->phase[p] != ACCEPTING) || m->number != px->number[p]) return;
  px->phase[p] = BACKING_OFF;
  px->retry_at[p] = px->now + px->retry[p];
  av_graph_mark_node(px->g, p, "rejected");
  av_notef(px->t, "%s has promised %d, so it rejects proposal %d: %s gives up this round and tries again in %d ticks",
           av_graph_label(px->g, px->proposers + m->acceptor), m->other, m->number, av_graph_label(px->g, p),
           px->retry[p]);
}

static void deliver(Paxos *px, const Message *m) {
  show_link(px, m->proposer, m->acceptor);
  const bool to_acceptor = m->kind == PREPARE || m->kind == ACCEPT;
  bool is_down = false;
  for (int k = 0; k < px->ndown; k++) is_down = is_down || px->down[k] == m->acceptor;
  if (to_acceptor && is_down) {
    return;  // lost: the acceptor has crashed
  }
  if (to_acceptor) {
    av_graph_inspect(px->g, m->proposer, px->proposers + m->acceptor);
  } else {
    av_graph_inspect(px->g, px->proposers + m->acceptor, m->proposer);
  }
  switch (m->kind) {
    case PREPARE:
      on_prepare(px, m);
      break;
    case PROMISE:
      on_promise(px, m);
      break;
    case ACCEPT:
      on_accept(px, m);
      break;
    case ACCEPTED:
      on_accepted(px, m);
      break;
    default:
      on_reject(px, m);
  }
}

// Is there anything to see at this tick: a proposer starting, a message arriving?
static bool busy(const Paxos *px, const int *starts) {
  for (int p = 0; p < px->proposers; p++) {
    if (starts[p] == px->now || px->retry_at[p] == px->now) return true;
  }
  for (int k = 0; k < px->in_flight.len; k++) {
    if (px->in_flight.items[k].arrives == px->now) return true;
  }
  return false;
}

// One unit of time: proposers that start or retry, then messages that arrive.
static void tick(Paxos *px, const int *starts) {
  px->now++;
  if (busy(px, starts)) {
    av_set(px->t, "time", av_int(px->now));
  }
  for (int p = 0; p < px->proposers; p++) {
    if (starts[p] == px->now || (px->retry_at[p] == px->now && px->phase[p] == BACKING_OFF)) prepare(px, p);
  }
  Messages arriving = {0};
  Messages later = {0};
  for (int k = 0; k < px->in_flight.len; k++) {
    const Message m = px->in_flight.items[k];
    if (m.arrives == px->now) {
      av_push(&arriving, m);
    } else {
      av_push(&later, m);
    }
  }
  px->in_flight = later;
  for (int k = 0; k < arriving.len; k++) {
    deliver(px, &arriving.items[k]);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Preparing");
  av_legend(t, "active", "Accepting");
  av_legend(t, "done", "Learned");
  av_legend(t, "rejected", "Backing off");
  av_legend(t, "visited", "Promised");
  av_legend(t, "path", "Accepted");
  av_legend(t, "pivot", "Down");
  AvGraph *g = av_graph(t, "cluster", av_get(input, "graph"), NULL);
  const AvJson *delay_rows = av_get(input, "delays");
  const int **delays = AV_NEW(const int *, av_len(delay_rows) > 0 ? av_len(delay_rows) : 1);
  for (int k = 0; k < av_len(delay_rows); k++) delays[k] = av_as_ints(av_at(delay_rows, k));
  // Run for the given number of ticks. Proposer p starts at tick starts[p] (never if -1) and would like
  // values[p] chosen.
  const int *starts = av_as_ints(av_get(input, "starts"));
  const AvJson *values = av_get(input, "values");
  const AvJson *down = av_get(input, "down");
  Paxos *paxos = new_paxos(g, t, av_as_ints(values), av_len(values), (const int *const *)delays,
                           av_as_ints(av_get(input, "retry")), av_as_ints(down), av_len(down));
  const int ticks = (int)av_get_int(input, "ticks");
  for (int k = 0; k < ticks; k++) {
    tick(paxos, starts);
  }
}

ALGOVIZ_TOPIC("systems/paxos", run);

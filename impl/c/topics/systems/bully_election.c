// Bully leader election: every process has a distinct id, and the live process with the highest id
// should be coordinator. A process that finds the coordinator gone sends an election message to every
// process with a higher id. Any of them that is alive answers, which tells the sender to stand aside,
// and holds an election of its own. A process that hears no answer before its timeout has the highest
// live id: it becomes coordinator and announces it to everyone below.
#include "algoviz/topic.h"

typedef enum { IDLE, ELECTING, WAITING, COORDINATOR, DOWN } State;
typedef enum { ELECTION, ANSWER, ANNOUNCE } Kind;
static const char *const kind_names[] = {"election", "answer", "coordinator"};

typedef struct {
  Kind kind;
  int sender;
  int receiver;
  int arrives;
} Message;
typedef AV_VEC(Message) Messages;

// [process, tick it goes down, tick it comes back or -1]
typedef struct {
  int process;
  int down;
  int up;
} Crash;

// [process, tick it finds the coordinator gone]
typedef struct {
  int process;
  int at;
} Detection;

typedef struct {
  AvGraph *g;
  AvTracer *t;
  AvPrng prng;
  int delay;    // a message takes 1 .. delay ticks
  int timeout;  // how long to wait for an answer: at least a round trip, 2 * delay
  int n;        // process p has id p + 1
  int now;
  State *state;
  int *coordinator;  // whom each process takes to be coordinator
  int *deadline;
  Messages in_flight;  // in the order they were sent
} Bully;

static Bully *new_bully(AvGraph *g, AvTracer *t, uint64_t seed, int delay, int timeout) {
  Bully *b = AV_NEW(Bully, 1);
  b->g = g;
  b->t = t;
  b->prng = av_prng(seed);
  b->delay = delay;
  b->timeout = timeout;
  const int n = av_graph_size(g);
  b->n = n;
  b->state = AV_NEW(State, n);  // zeroed: IDLE
  b->coordinator = AV_NEW(int, n);
  b->deadline = AV_NEW(int, n);
  for (int p = 0; p < n; p++) {
    b->coordinator[p] = n - 1;
    b->deadline[p] = -1;
  }
  for (int p = 0; p < n; p++) {
    av_graph_set_value(g, p, n);  // everyone starts out following the highest id
  }
  b->state[n - 1] = COORDINATOR;
  av_graph_mark_node(g, n - 1, "done");
  return b;
}

static void send_message(Bully *b, Kind kind, int sender, int receiver) {
  const int arrives = b->now + 1 + av_prng_next_int(&b->prng, b->delay);
  av_push(&b->in_flight, (Message){kind, sender, receiver, arrives});
  av_graph_label_edge(b->g, sender, receiver, kind_names[kind]);
}

// Label the link between u and v with the oldest message still on it, if any.
static void show_link(Bully *b, int u, int v) {
  for (int k = 0; k < b->in_flight.len; k++) {
    const Message m = b->in_flight.items[k];
    if ((m.sender == u && m.receiver == v) || (m.sender == v && m.receiver == u)) {
      av_graph_label_edge(b->g, u, v, kind_names[m.kind]);
      return;
    }
  }
  av_graph_label_edge(b->g, u, v, NULL);
}

// Challenge every process with a higher id, and wait for an answer.
static void start_election(Bully *b, int p) {
  b->state[p] = ELECTING;
  av_graph_mark_node(b->g, p, "frontier");
  b->deadline[p] = b->now + b->timeout;
  for (int q = p + 1; q < b->n; q++) {
    send_message(b, ELECTION, p, q);
  }
}

static void become_coordinator(Bully *b, int p) {
  b->state[p] = COORDINATOR;
  b->deadline[p] = -1;
  b->coordinator[p] = p;
  av_graph_mark_node(b->g, p, "done");
  av_graph_set_value(b->g, p, p + 1);
  for (int q = 0; q < p; q++) {
    send_message(b, ANNOUNCE, p, q);
  }
}

static void deliver(Bully *b, Message m) {
  show_link(b, m.sender, m.receiver);
  const int r = m.receiver;
  if (b->state[r] == DOWN) return;  // lost: nobody is listening
  av_graph_inspect(b->g, m.sender, r);
  if (m.kind == ELECTION) {
    send_message(b, ANSWER, r, m.sender);  // "I am alive and outrank you"
    if (b->state[r] == IDLE || b->state[r] == COORDINATOR) start_election(b, r);
  } else if (m.kind == ANSWER) {
    if (b->state[r] == ELECTING) {
      b->state[r] = WAITING;  // someone higher is alive: wait for its announcement
      av_graph_mark_node(b->g, r, "visited");
      b->deadline[r] = b->now + 2 * b->timeout;  // the winner's own timeout and a round trip
    }
  } else {
    if (m.sender < r) {
      if (b->state[r] == IDLE || b->state[r] == COORDINATOR) {
        av_notef(b->t, "%s claims to be coordinator, but %s has a higher id and challenges it",
                 av_graph_label(b->g, m.sender), av_graph_label(b->g, r));
        start_election(b, r);
      }
      return;
    }
    b->state[r] = IDLE;
    b->deadline[r] = -1;
    b->coordinator[r] = m.sender;
    av_graph_mark_node(b->g, r, "idle");
    av_graph_set_value(b->g, r, m.sender + 1);
  }
}

// Is there anything to see at this tick: a message arriving, a timer firing, a crash?
static bool busy(const Bully *b, const Crash *crashes, int ncrashes, const Detection *detections, int ndetections) {
  for (int k = 0; k < b->in_flight.len; k++) {
    if (b->in_flight.items[k].arrives == b->now) return true;
  }
  for (int p = 0; p < b->n; p++) {
    if (b->deadline[p] == b->now) return true;
  }
  for (int k = 0; k < ncrashes; k++) {
    if (crashes[k].down == b->now || crashes[k].up == b->now) return true;
  }
  for (int k = 0; k < ndetections; k++) {
    if (detections[k].at == b->now) return true;
  }
  return false;
}

// One unit of time: crashes and restarts, then processes that notice the coordinator is gone, then
// messages that arrive, then timers that run out.
static void tick(Bully *b, const Crash *crashes, int ncrashes, const Detection *detections, int ndetections) {
  AvGraph *g = b->g;
  AvTracer *t = b->t;
  b->now++;
  if (busy(b, crashes, ncrashes, detections, ndetections)) {
    av_set(t, "time", av_int(b->now));
  }
  for (int k = 0; k < ncrashes; k++) {
    const Crash crash = crashes[k];
    if (crash.down == b->now) {
      b->state[crash.process] = DOWN;
      b->deadline[crash.process] = -1;
      av_graph_mark_node(g, crash.process, "rejected");
      av_notef(t, "%s crashes", av_graph_label(g, crash.process));
    } else if (crash.up == b->now) {
      av_notef(t, "%s restarts and holds an election at once", av_graph_label(g, crash.process));
      start_election(b, crash.process);
    }
  }
  for (int k = 0; k < ndetections; k++) {
    const Detection detection = detections[k];
    if (detection.at == b->now && b->state[detection.process] == IDLE) {
      av_notef(t, "%s gets no reply from coordinator %s and starts an election", av_graph_label(g, detection.process),
               av_graph_label(g, b->coordinator[detection.process]));
      start_election(b, detection.process);
    }
  }
  Messages arriving = {0};
  Messages later = {0};
  for (int k = 0; k < b->in_flight.len; k++) {
    const Message m = b->in_flight.items[k];
    if (m.arrives == b->now) {
      av_push(&arriving, m);
    } else {
      av_push(&later, m);
    }
  }
  b->in_flight = later;
  for (int k = 0; k < arriving.len; k++) {
    deliver(b, arriving.items[k]);
  }
  for (int p = 0; p < b->n; p++) {
    if (b->deadline[p] != b->now) continue;
    if (b->state[p] == ELECTING) {
      av_notef(t, "No answer reached %s within %d ticks: no live process outranks it, so it is coordinator",
               av_graph_label(g, p), b->timeout);
      become_coordinator(b, p);
    } else if (b->state[p] == WAITING) {
      av_notef(t, "%s was answered but never told who won: the process above it must have failed, so it starts again",
               av_graph_label(g, p));
      start_election(b, p);
    }
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Electing");
  av_legend(t, "visited", "Outranked");
  av_legend(t, "done", "Coordinator");
  av_legend(t, "rejected", "Down");
  AvGraph *g = av_graph(t, "processes", av_get(input, "graph"), NULL);
  const AvJson *crash_list = av_get(input, "crashes");
  const int ncrashes = av_len(crash_list);
  Crash *crashes = AV_NEW(Crash, ncrashes);
  for (int k = 0; k < ncrashes; k++) {
    const AvJson *c = av_at(crash_list, k);
    crashes[k] = (Crash){(int)av_at_int(c, 0), (int)av_at_int(c, 1), (int)av_at_int(c, 2)};
  }
  const AvJson *detection_list = av_get(input, "detections");
  const int ndetections = av_len(detection_list);
  Detection *detections = AV_NEW(Detection, ndetections);
  for (int k = 0; k < ndetections; k++) {
    const AvJson *d = av_at(detection_list, k);
    detections[k] = (Detection){(int)av_at_int(d, 0), (int)av_at_int(d, 1)};
  }
  Bully *bully = new_bully(g, t, (uint64_t)av_get_int(input, "seed"), (int)av_get_int(input, "delay"),
                           (int)av_get_int(input, "timeout"));
  const int ticks = (int)av_get_int(input, "ticks");
  for (int k = 0; k < ticks; k++) {
    tick(bully, crashes, ncrashes, detections, ndetections);
  }
}

ALGOVIZ_TOPIC("systems/bully-election", run);

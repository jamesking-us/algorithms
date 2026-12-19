// Chandy-Lamport snapshot: record a consistent global state of processes that keep passing messages
// over FIFO channels, without stopping them. The initiator records its own state and sends a marker on
// every outgoing channel. A process that receives its first marker records its state, sends markers on
// all its outgoing channels, and starts recording what arrives on its other incoming channels; each
// channel's recording stops when the marker comes down it. What a channel recorded is what was in
// flight across the cut.
#include "algoviz/topic.h"

enum { MARKER = -1 };   // a message is a number of tokens, or the marker
enum { RECORDED = 0 };  // the column of the snapshot table

typedef struct {
  int u;  // channel c runs from process u to process v
  int v;
} Channel;

typedef struct {
  AvGraph *g;
  AvTracer *t;
  int n;
  int *tokens;
  Channel *channels;
  int nchannels;
  AvInts *queue;  // oldest message first
  bool *state_recorded;
  bool *recording;
  AvGrid *snapshot;
} Snapshot;

static Snapshot *new_snapshot(AvGraph *g, AvTracer *t, const int *tokens) {
  Snapshot *s = AV_NEW(Snapshot, 1);
  s->g = g;
  s->t = t;
  const int n = av_graph_size(g);
  s->n = n;
  s->tokens = AV_NEW(int, n);
  memcpy(s->tokens, tokens, sizeof(int) * (size_t)n);
  const int m = av_graph_edge_count(g);
  s->nchannels = m;
  s->channels = AV_NEW(Channel, m);
  for (int k = 0; k < m; k++) {
    const AvEdge e = av_graph_edge(g, k);
    s->channels[k] = (Channel){e.u, e.v};
  }
  s->queue = AV_NEW(AvInts, m);
  s->state_recorded = AV_NEW(bool, n);
  s->recording = AV_NEW(bool, m);
  const char **rows = AV_NEW(const char *, n + m);
  for (int p = 0; p < n; p++) rows[p] = av_graph_label(g, p);
  for (int c = 0; c < m; c++) {
    rows[n + c] = av_format("%s to %s", av_graph_label(g, s->channels[c].u), av_graph_label(g, s->channels[c].v));
  }
  const char *columns[] = {"recorded"};
  s->snapshot = av_table(t, "snapshot", rows, n + m, columns, 1);
  int total = 0;
  for (int p = 0; p < n; p++) {
    av_graph_set_value(g, p, s->tokens[p]);
    total += s->tokens[p];
  }
  av_set(t, "tokens", av_int(total));
  return s;
}

static int channel(const Snapshot *s, int u, int v) {
  for (int c = 0; c < s->nchannels; c++) {
    if (s->channels[c].u == u && s->channels[c].v == v) return c;
  }
  return -1;
}

// Label a channel with what is in it, the next message to arrive first; M is a marker.
static void show(Snapshot *s, int c) {
  const Channel ch = s->channels[c];
  if (s->queue[c].len == 0) {
    av_graph_label_edge(s->g, ch.u, ch.v, NULL);
    return;
  }
  const char *text = "";
  for (int k = 0; k < s->queue[c].len; k++) {
    const int m = s->queue[c].items[k];
    const char *shown = m == MARKER ? "M" : av_format("%d", m);
    text = av_format("%s%s%s", text, text[0] != '\0' ? " " : "", shown);
  }
  av_graph_label_edge(s->g, ch.u, ch.v, text);
}

static void send_message(Snapshot *s, int u, int v, int message) {
  const int c = channel(s, u, v);
  if (c < 0) av_fail("there is no channel from %d to %d", u, v);
  av_push(&s->queue[c], message);
  show(s, c);
}

static void finish_channel(Snapshot *s, int c) {
  av_graph_mark_edge(s->g, s->channels[c].u, s->channels[c].v, "done");
  av_grid_mark(s->snapshot, s->n + c, RECORDED, "done");
}

// Process p sends some of its tokens to q.
static void transfer(Snapshot *s, int p, int q, int amount) {
  s->tokens[p] -= amount;
  av_graph_set_value(s->g, p, s->tokens[p]);
  send_message(s, p, q, amount);
}

// Process p records its own state, sends a marker on every outgoing channel and starts recording
// every incoming channel except `via`, the one its first marker came down (-1 for the initiator).
static void record_state(Snapshot *s, int p, int via) {
  s->state_recorded[p] = true;
  av_grid_set(s->snapshot, p, RECORDED, s->tokens[p]);
  av_graph_mark_node(s->g, p, "done");
  for (int c = 0; c < s->nchannels; c++) {
    if (s->channels[c].u == p) send_message(s, p, s->channels[c].v, MARKER);
  }
  for (int c = 0; c < s->nchannels; c++) {
    if (s->channels[c].v == p && c != via) {
      s->recording[c] = true;
      av_grid_set(s->snapshot, s->n + c, RECORDED, 0);
      av_graph_mark_edge(s->g, s->channels[c].u, s->channels[c].v, "frontier");
    }
  }
}

// The oldest message on channel c arrives.
static void receive(Snapshot *s, int c) {
  if (c < 0 || s->queue[c].len == 0) av_fail("no message to receive");
  const int u = s->channels[c].u;
  const int v = s->channels[c].v;
  const int message = s->queue[c].items[0];
  av_remove(&s->queue[c], 0);
  av_graph_inspect(s->g, u, v);
  show(s, c);
  if (message == MARKER) {
    if (!s->state_recorded[v]) {
      av_notef(s->t, "%s gets its first marker, from %s: it records its %d tokens, and the channel from %s as empty",
               av_graph_label(s->g, v), av_graph_label(s->g, u), s->tokens[v], av_graph_label(s->g, u));
      av_grid_set(s->snapshot, s->n + c, RECORDED, 0);
      finish_channel(s, c);
      record_state(s, v, c);
    } else {
      s->recording[c] = false;
      finish_channel(s, c);
    }
    return;
  }
  s->tokens[v] += message;
  av_graph_set_value(s->g, v, s->tokens[v]);
  if (s->recording[c]) {  // sent before u recorded its state, received after v recorded its own
    const int recorded = av_grid_get(s->snapshot, s->n + c, RECORDED);
    av_grid_set(s->snapshot, s->n + c, RECORDED, recorded + message);
    av_notef(s->t,
             "This message of %d was in flight across the cut: it goes into the record of the channel from %s to %s",
             message, av_graph_label(s->g, u), av_graph_label(s->g, v));
  }
}

static bool any_in_flight(const Snapshot *s) {
  for (int c = 0; c < s->nchannels; c++) {
    if (s->queue[c].len > 0) return true;
  }
  return false;
}

// Deliver everything still in the channels, a message from each in turn, so every marker arrives.
static void drain(Snapshot *s) {
  while (any_in_flight(s)) {
    for (int c = 0; c < s->nchannels; c++) {
      if (s->queue[c].len > 0) receive(s, c);
    }
  }
}

// Play the events, then drain the channels. An event is ["send", p, q, k] (p sends k tokens to q),
// ["receive", p, q] (the oldest message from p to q arrives) or ["snapshot", p] (p starts a snapshot).
static void chandy_lamport(AvGraph *g, AvTracer *t, const int *tokens, const AvJson *events) {
  Snapshot *s = new_snapshot(g, t, tokens);
  for (int k = 0; k < av_len(events); k++) {
    const AvJson *event = av_at(events, k);
    const char *kind = av_at_str(event, 0);
    const int p = (int)av_at_int(event, 1);
    if (strcmp(kind, "send") == 0) {
      transfer(s, p, (int)av_at_int(event, 2), (int)av_at_int(event, 3));
    } else if (strcmp(kind, "receive") == 0) {
      receive(s, channel(s, p, (int)av_at_int(event, 2)));
    } else if (!s->state_recorded[p]) {
      av_notef(t, "%s starts a snapshot: it records its %d tokens and sends a marker on each of its outgoing channels",
               av_graph_label(g, p), s->tokens[p]);
      record_state(s, p, -1);
    }
  }
  drain(s);
  int total = 0;
  for (int row = 0; row < av_grid_rows(s->snapshot); row++) {
    total += av_grid_get(s->snapshot, row, RECORDED);
  }
  av_set(t, "tokens in snapshot", av_int(total));
  av_notef(t,
           "The snapshot holds %d tokens, as many as the system has always had: no token is counted twice and none "
           "is missed",
           total);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Recording");
  av_legend(t, "done", "Recorded");
  AvGraph *g = av_graph(t, "processes", av_get(input, "graph"), NULL);
  chandy_lamport(g, t, av_as_ints(av_get(input, "tokens")), av_get(input, "events"));
}

ALGOVIZ_TOPIC("systems/chandy-lamport-snapshot", run);

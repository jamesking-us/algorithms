// Quorum replication: a key is kept on N replicas, a write is acknowledged once W of them have
// stored it, and a read answers once R of them have replied. Versions are numbered by the one client
// that writes, so the reader keeps the highest version it hears. When R + W > N every read quorum
// shares a replica with every write quorum, so a read sees the latest acknowledged write. After
// answering, the reader writes the newest copy back to any replica that replied with an older one (read
// repair). While a replica is down, the next node on the ring takes its copy with a hint saying whose it
// is, and hands it back when the replica returns (a sloppy quorum with hinted handoff).
#include <stdbool.h>
#include <string.h>

#include "algoviz/topic.h"

enum { VERSION = 0, VALUE = 1, HINT = 2 };  // the columns of the replicas table

typedef struct {
  const char *op;  // "write", "read", "down" or "up"
  int value;
  AvInts replies;  // the nodes that answer, in the order they answer
  int node;
} Op;

// A target of a request: the node, and the replica it stands in for, or -1.
typedef struct {
  int first;
  int second;
} Target;
typedef AV_VEC(Target) Targets;

// The replica a target stands in for, or -1 if it is on the preference list itself.
static int owner_of(const Targets *targets, int node) {
  for (int k = 0; k < targets->len; k++) {
    if (targets->items[k].first == node) return targets->items[k].second;
  }
  return -1;
}

static const char *join(const AvStrs *parts) {
  const char *out = "";
  for (int i = 0; i < parts->len; i++) out = av_format("%s%s%s", out, i == 0 ? "" : ", ", parts->items[i]);
  return out;
}

static const char **row_labels(const AvGraph *g, int count) {
  const char **out = AV_NEW(const char *, count > 0 ? count : 1);
  for (int i = 0; i < count; i++) out[i] = av_graph_label(g, i);
  return out;
}

typedef struct {
  AvGraph *g;
  AvTracer *t;
  int replicas;
  int client;
  int n, r, w;
  int *version;
  int *value;
  int *hint;
  bool *down;
  const char **shown;  // the mark each node shows
  AvInts labelled;     // replicas whose link to the client carries a label
  int writes;          // the client numbers its writes: version 1 is the initial value
  int acknowledged;    // the version of the latest write that reached W replicas
  AvGrid *table;
} Cluster;

static void store(Cluster *c, int node, int version, int value) {
  c->version[node] = version;
  c->value[node] = value;
  av_grid_set(c->table, node, VERSION, version);
  av_grid_set(c->table, node, VALUE, value);
}

// Store a version on a node unless it has a newer one; a stand-in also records whose copy it is.
static void put(Cluster *c, int node, int owner, int version, int value) {
  if (version > c->version[node]) store(c, node, version, value);
  if (owner >= 0 && c->hint[node] != owner) {
    c->hint[node] = owner;
    av_grid_set_text(c->table, node, HINT, av_graph_label(c->g, owner));
  }
}

// Mark every node: down, holding a hinted copy, up to date, stale, or holding nothing.
static void paint(Cluster *c) {
  int newest = c->version[0];
  for (int i = 1; i < c->replicas; i++) {
    if (newest < c->version[i]) newest = c->version[i];
  }
  for (int i = 0; i < c->replicas; i++) {
    const char *state;
    if (c->down[i]) {
      state = "pivot";
    } else if (c->hint[i] >= 0) {
      state = "frontier";
    } else if (c->version[i] == 0) {
      state = "idle";
    } else if (c->version[i] == newest) {
      state = "done";
    } else {
      state = "rejected";
    }
    if (strcmp(state, c->shown[i]) != 0) {
      av_graph_mark_node(c->g, i, state);
      c->shown[i] = state;
    }
  }
}

static void send_message(Cluster *c, int node, const char *text) {
  av_graph_label_edge(c->g, c->client, node, text);
  if (!av_ints_contains(&c->labelled, node)) av_push(&c->labelled, node);
}

static void clear_links(Cluster *c) {
  for (int k = 0; k < c->labelled.len; k++) av_graph_label_edge(c->g, c->client, c->labelled.items[k], NULL);
  c->labelled.len = 0;
}

// The first N nodes that are up, walking the ring from the key's home. A node beyond the preference
// list stands in for the first replica of the list that is down.
static Targets targets_of(const Cluster *c) {
  AvInts missing = {0};
  for (int i = 0; i < c->n; i++) {
    if (c->down[i]) av_push(&missing, i);
  }
  Targets chosen = {0};
  int next_missing = 0;
  for (int i = 0; i < c->replicas; i++) {
    if (chosen.len == c->n) break;
    if (c->down[i]) continue;
    if (i < c->n) {
      av_push(&chosen, ((Target){i, -1}));
    } else {
      if (next_missing >= missing.len) av_fail("no down replica left for a stand-in");
      const int owner = missing.items[next_missing++];
      av_push(&chosen, ((Target){i, owner}));
    }
  }
  return chosen;
}

static Cluster *new_cluster(AvGraph *g, AvTracer *t, int n, int r, int w, int initial) {
  Cluster *c = AV_NEW(Cluster, 1);
  c->g = g;
  c->t = t;
  c->replicas = av_graph_size(g) - 1;  // nodes 0 .. replicas - 1 form the ring; the last node is the client
  c->client = c->replicas;
  c->n = n;
  c->r = r;
  c->w = w;
  const int size = c->replicas > 0 ? c->replicas : 1;
  c->version = AV_NEW(int, size);  // 0: the node holds no copy of the key
  c->value = AV_NEW(int, size);
  c->hint = AV_NEW(int, size);  // the replica a stand-in holds its copy for, or -1
  c->down = AV_NEW(bool, size);
  c->shown = AV_NEW(const char *, size);
  for (int i = 0; i < c->replicas; i++) {
    c->hint[i] = -1;
    c->shown[i] = "idle";
  }
  c->writes = 0;
  c->acknowledged = 0;
  static const char *const cols[] = {"version", "value", "hint for"};
  c->table = av_table(t, "replicas", row_labels(g, c->replicas), c->replicas, cols, 3);
  av_set(t, "N", av_int(n));
  av_set(t, "R", av_int(r));
  av_set(t, "W", av_int(w));
  for (int i = 0; i < n; i++) store(c, i, 1, initial);  // the key's preference list: the first N nodes on the ring
  c->acknowledged = 1;
  paint(c);
  return c;
}

// Send the new version to every target; the ones in `replies` store it and acknowledge, in that
// order. Return whether W acknowledgements came back.
static bool write_value(Cluster *c, int value, const AvInts *replies) {
  clear_links(c);
  c->writes++;
  const int version = c->writes + 1;
  av_set(c->t, "operation", av_str(av_format("write %d as version %d", value, version)));
  Targets targets = targets_of(c);
  for (int k = 0; k < targets.len; k++) {
    const Target target = targets.items[k];
    send_message(c, target.first, av_format("put #%d", version));
    if (target.second >= 0) {
      const char *owner = av_graph_label(c->g, target.second);
      av_notef(c->t, "%s is down: %s takes its copy, with a hint that it belongs to %s", owner,
               av_graph_label(c->g, target.first), owner);
    }
  }
  int acks = 0;
  for (int k = 0; k < replies->len; k++) {
    const int node = replies->items[k];
    const int owner = owner_of(&targets, node);
    av_graph_inspect(c->g, c->client, node);
    put(c, node, owner, version, value);
    send_message(c, node, "ack");
    acks++;
    if (acks == c->w) {
      c->acknowledged = version;
      av_set(c->t, "acknowledged", av_int(version));
      av_notef(c->t, "W = %d acknowledged: the client is told the write succeeded", c->w);
    }
  }
  paint(c);
  AvStrs lost = {0};
  for (int k = 0; k < targets.len; k++) {
    if (!av_ints_contains(replies, targets.items[k].first)) av_push(&lost, av_graph_label(c->g, targets.items[k].first));
  }
  if (lost.len == 1) {
    av_notef(c->t, "The put to %s is lost: it keeps the older version", lost.items[0]);
  } else if (lost.len > 0) {
    av_notef(c->t, "The puts to %s are lost: they keep the older version", join(&lost));
  }
  if (acks == 0) {
    av_notef(c->t, "No acknowledgements of W = %d: the write failed", c->w);
  } else if (acks < c->w) {
    AvStrs kept = {0};
    for (int k = 0; k < replies->len; k++) av_push(&kept, av_graph_label(c->g, replies->items[k]));
    av_notef(c->t,
             "Only %d of W = %d acknowledged: the client is told the write failed, yet version %d stays on %s and "
             "nothing removes it",
             acks, c->w, version, join(&kept));
  }
  return acks >= c->w;
}

// Ask every target; answer with the newest of the first R replies, then repair every replica that
// replied with an older version. Return the value read, or -1 if fewer than R replied.
static int read_value(Cluster *c, const AvInts *replies) {
  clear_links(c);
  av_set(c->t, "operation", av_str("read"));
  Targets targets = targets_of(c);
  for (int k = 0; k < targets.len; k++) send_message(c, targets.items[k].first, "get");
  int answer = -1;
  int best = -1;
  for (int k = 0; k < replies->len; k++) {
    const int node = replies->items[k];
    av_graph_inspect(c->g, node, c->client);
    const int version = av_grid_get(c->table, node, VERSION);
    const int value = av_grid_get(c->table, node, VALUE);
    send_message(c, node, version > 0 ? av_format("#%d = %d", version, value) : "no copy");
    if (k < c->r && version > best) {
      best = version;
      answer = value;
    }
    if (k == c->r - 1) {
      av_set(c->t, "read", av_int(answer));
      const char *said =
          av_format("Replies from R = %d: the newest is version %d, so the read returns %d", c->r, best, answer);
      if (best < c->acknowledged) {
        av_notef(c->t, "%s, a stale value, though version %d was acknowledged", said, c->acknowledged);
      } else {
        av_note(c->t, said);
      }
    }
  }
  if (replies->len < c->r) {
    av_notef(c->t, "Only %d of R = %d replied: the read fails", replies->len, c->r);
    return -1;
  }
  int newest = 0;
  for (int k = 0; k < replies->len; k++) {
    if (newest < c->version[replies->items[k]]) newest = c->version[replies->items[k]];
  }
  int source = -1;
  for (int k = 0; k < replies->len; k++) {
    const int node = replies->items[k];
    if (source < 0 && c->version[node] == newest) source = node;
  }
  for (int k = 0; k < replies->len; k++) {
    const int node = replies->items[k];
    if (c->version[node] < newest) {
      const int owner = owner_of(&targets, node);
      put(c, node, owner, newest, c->value[source]);
      send_message(c, node, av_format("repair #%d", newest));
      av_notef(c->t, "Read repair: %s answered with an older version, so it is sent version %d",
               av_graph_label(c->g, node), newest);
    }
  }
  paint(c);
  return answer;
}

static void fail(Cluster *c, int node) {
  clear_links(c);
  c->down[node] = true;
  av_set(c->t, "operation", av_str(av_format("%s goes down", av_graph_label(c->g, node))));
  paint(c);
}

// The node comes back; every stand-in holding a copy for it hands the copy over and drops it.
static void recover(Cluster *c, int node) {
  clear_links(c);
  c->down[node] = false;
  av_set(c->t, "operation", av_str(av_format("%s comes back", av_graph_label(c->g, node))));
  for (int holder = 0; holder < c->replicas; holder++) {
    if (c->hint[holder] != node) continue;
    bool linked = false;
    for (int k = 0; k < av_graph_edge_count(c->g); k++) {
      const AvEdge e = av_graph_edge(c->g, k);
      if ((e.u == holder && e.v == node) || (e.u == node && e.v == holder)) linked = true;
    }
    if (!linked) av_graph_add_edge(c->g, holder, node, 1);
    av_graph_label_edge(c->g, holder, node, av_format("handoff #%d", c->version[holder]));
    if (c->version[holder] > c->version[node]) store(c, node, c->version[holder], c->value[holder]);
    av_notef(c->t, "Hinted handoff: %s gives %s the copy it kept for it, then deletes its own",
             av_graph_label(c->g, holder), av_graph_label(c->g, node));
    c->hint[holder] = -1;
    c->version[holder] = 0;
    c->value[holder] = 0;
    av_grid_clear(c->table, holder, VERSION);
    av_grid_clear(c->table, holder, VALUE);
    av_grid_clear(c->table, holder, HINT);
    if (linked) {
      av_graph_label_edge(c->g, holder, node, NULL);
    } else {
      av_graph_remove_edge(c->g, holder, node);
    }
  }
  paint(c);
}

// Apply the operations in order. Replies name nodes by number.
static void replicate(AvGraph *g, AvTracer *t, int n, int r, int w, int initial, const Op *ops, int nops) {
  Cluster *cluster = new_cluster(g, t, n, r, w, initial);
  for (int k = 0; k < nops; k++) {
    const Op *op = &ops[k];
    if (strcmp(op->op, "write") == 0) {
      write_value(cluster, op->value, &op->replies);
    } else if (strcmp(op->op, "read") == 0) {
      read_value(cluster, &op->replies);
    } else if (strcmp(op->op, "down") == 0) {
      fail(cluster, op->node);
    } else {
      recover(cluster, op->node);
    }
  }
}

static int index_of(const AvGraph *g, const char *name) {
  for (int i = 0; i < av_graph_size(g); i++) {
    if (strcmp(av_graph_label(g, i), name) == 0) return i;
  }
  return -1;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Up to date");
  av_legend(t, "rejected", "Stale");
  av_legend(t, "frontier", "Holds a hint");
  av_legend(t, "pivot", "Down");
  AvGraph *g = av_graph(t, "ring", av_get(input, "graph"), NULL);
  const AvJson *items = av_get(input, "ops");
  const int nops = av_len(items);
  Op *ops = AV_NEW(Op, nops > 0 ? nops : 1);
  for (int k = 0; k < nops; k++) {
    const AvJson *item = av_at(items, k);
    Op *op = &ops[k];
    op->node = -1;
    op->op = av_get_str(item, "op");
    if (strcmp(op->op, "write") == 0 || strcmp(op->op, "read") == 0) {
      const AvJson *names = av_get(item, "replies");
      for (int j = 0; j < av_len(names); j++) {
        const int node = index_of(g, av_at_str(names, j));
        av_push(&op->replies, node);
      }
      if (av_has(item, "value")) op->value = (int)av_get_int(item, "value");
    } else {
      op->node = index_of(g, av_get_str(item, "node"));
    }
  }
  replicate(g, t, (int)av_get_int(input, "n"), (int)av_get_int(input, "r"), (int)av_get_int(input, "w"),
            (int)av_get_int(input, "initial"), ops, nops);
}

ALGOVIZ_TOPIC("systems/quorum-replication", run);

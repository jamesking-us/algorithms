// Dinic's maximum flow: layer the network by distance from the source, then fill every shortest path at once.
#include "algoviz/topic.h"

enum { FLOW = 0, CAPACITY = 1 };  // the two rows of the table

static const char **edge_names(const AvGraph *g) {
  const char **names = AV_NEW(const char *, av_graph_edge_count(g));
  for (int k = 0; k < av_graph_edge_count(g); k++) {
    AvEdge edge = av_graph_edge(g, k);
    names[k] = av_format("%s→%s", av_graph_label(g, edge.u), av_graph_label(g, edge.v));
  }
  return names;
}

// A directed graph whose edge weights are capacities, and the flow currently on each edge.
typedef struct {
  AvGraph *g;
  AvTracer *t;
  AvGrid *table;
  int edges;
  int *tail;
  int *head;
  int *capacity;
  int *flow;
  AvInts *touching;  // the edges into and out of each node
  int *level;        // how many edges from the source, or -1 if out of reach
  int *next_edge;    // where each node resumes in its list of edges
  bool *dead_end;
  bool explained;  // whether the note about dead ends has been shown
} FlowNetwork;

static FlowNetwork make_network(AvGraph *g, AvTracer *t) {
  int n = av_graph_size(g);
  int m = av_graph_edge_count(g);
  static const char *const rows[] = {"flow", "limit"};
  FlowNetwork net = {g,
                     t,
                     av_table(t, "edges", rows, 2, edge_names(g), m),
                     m,
                     AV_NEW(int, m),
                     AV_NEW(int, m),
                     AV_NEW(int, m),
                     AV_NEW(int, m),
                     AV_NEW(AvInts, n),
                     AV_NEW(int, n),
                     AV_NEW(int, n),
                     AV_NEW(bool, n),
                     false};
  for (int u = 0; u < n; u++) net.level[u] = -1;
  for (int k = 0; k < m; k++) {
    AvEdge edge = av_graph_edge(g, k);
    net.tail[k] = edge.u;
    net.head[k] = edge.v;
    net.capacity[k] = (int)edge.weight;
  }
  for (int k = 0; k < m; k++) {
    av_grid_set(net.table, CAPACITY, k, net.capacity[k]);
    av_grid_set(net.table, FLOW, k, 0);
    av_push(&net.touching[net.tail[k]], k);
    av_push(&net.touching[net.head[k]], k);
  }
  return net;
}

static int other_end(const FlowNetwork *net, int k, int u) { return net->tail[k] == u ? net->head[k] : net->tail[k]; }

// How much more can leave u along edge k: spare capacity forwards, or flow to cancel backwards.
static int room(const FlowNetwork *net, int k, int u) {
  return net->tail[k] == u ? net->capacity[k] - net->flow[k] : net->flow[k];
}

// Colour edge k by how full it is.
static void show(FlowNetwork *net, int k) {
  AvGraph *g = net->g;
  if (net->flow[k] == net->capacity[k]) {
    av_graph_mark_edge(g, net->tail[k], net->head[k], "rejected");  // full: no room left forwards
  } else if (net->flow[k] > 0) {
    av_graph_mark_edge(g, net->tail[k], net->head[k], "visited");
  } else {
    av_graph_mark_edge(g, net->tail[k], net->head[k], "idle");
  }
}

// Breadth-first search using only edges with room: give every node it reaches its level.
// Returns whether the sink was reached, and stops there: nothing as far away as the sink
// can be on a shortest path to it. Each node's pointer goes back to its first edge.
static bool find_levels(FlowNetwork *net, int source, int sink) {
  AvGraph *g = net->g;
  const int n = av_graph_size(g);
  for (int u = 0; u < n; u++) {
    if (net->dead_end[u]) {
      net->dead_end[u] = false;
      av_graph_mark_node(g, u, "idle");
    }
  }
  bool *shown = AV_NEW(bool, n);
  for (int u = 0; u < n; u++) {
    shown[u] = net->level[u] != -1;
  }
  for (int u = 0; u < n; u++) {
    net->level[u] = -1;
    net->next_edge[u] = 0;
  }
  net->level[source] = 0;
  av_graph_set_value(g, source, 0);
  AvInts queue = {0};
  av_push(&queue, source);
  for (int next = 0; next < queue.len && net->level[sink] == -1; next++) {
    int u = queue.items[next];
    for (int i = 0; i < net->touching[u].len; i++) {
      int k = net->touching[u].items[i];
      int v = other_end(net, k, u);
      if (room(net, k, u) > 0 && net->level[v] == -1 && net->level[sink] == -1) {
        av_graph_inspect(g, net->tail[k], net->head[k]);
        net->level[v] = net->level[u] + 1;
        av_graph_set_value(g, v, net->level[v]);
        av_push(&queue, v);
      }
    }
  }
  for (int u = 0; u < n; u++) {
    if (shown[u] && net->level[u] == -1) {
      av_graph_clear_value(g, u);  // reached in the last phase, out of reach now
    }
  }
  return net->level[sink] != -1;
}

// Send `amount` more out of u along edge k. Against the edge's direction, that removes flow.
static void push(FlowNetwork *net, int k, int u, int amount) {
  if (net->tail[k] != u) {
    av_notef(net->t, "The path runs backwards along %s → %s: %d of that edge's flow is sent another way",
             av_graph_label(net->g, net->tail[k]), av_graph_label(net->g, net->head[k]), amount);
  }
  net->flow[k] += net->tail[k] == u ? amount : -amount;
  av_grid_set(net->table, FLOW, k, net->flow[k]);
  show(net, k);
}

// Depth-first search: send up to `limit` from u to the sink along one path that gains a level
// at every step. Returns how much was sent. An edge that turns out to be useless is never
// looked at again in this phase, because the node's pointer has moved past it.
static int send_flow(FlowNetwork *net, int u, int sink, int limit) {
  AvGraph *g = net->g;
  AvTracer *t = net->t;
  if (u == sink) {
    av_set(t, "bottleneck", av_int(limit));
    return limit;
  }
  av_enter_with(t, "send", {"node", av_str(av_graph_label(g, u))}, {"limit", av_int(limit)});
  while (net->next_edge[u] < net->touching[u].len) {
    int k = net->touching[u].items[net->next_edge[u]];
    int v = other_end(net, k, u);
    if (room(net, k, u) > 0 && net->level[v] == net->level[u] + 1 && !net->dead_end[v]) {
      av_graph_mark_edge(g, net->tail[k], net->head[k], "path");
      int r = room(net, k, u);
      int sent = send_flow(net, v, sink, limit < r ? limit : r);
      if (sent > 0) {
        push(net, k, u, sent);
        av_exit(t);
        return sent;  // the pointer stays: this edge may have room for the next path too
      }
      show(net, k);
      if (!net->explained) {
        net->explained = true;
        av_notef(t, "Nothing more can leave %s in this phase. %s's pointer moves on, so the phase never tries %s → %s again",
                 av_graph_label(g, v), av_graph_label(g, u), av_graph_label(g, net->tail[k]),
                 av_graph_label(g, net->head[k]));
      }
    }
    net->next_edge[u]++;
  }
  if (net->level[u] > 0) {
    net->dead_end[u] = true;  // nothing more can leave u in this phase
    av_graph_mark_node(g, u, "rejected");
  }
  av_exit(t);
  return 0;
}

typedef struct {
  int total;          // the value of a maximum flow
  int *flow;          // the flow on each edge
  bool *source_side;  // which nodes are on the source's side of a minimum cut
  int phases;         // how many phases it took
} Result;

static Result max_flow(AvGraph *g, AvTracer *t, int source, int sink) {
  FlowNetwork net = make_network(g, t);
  av_graph_mark_node(g, sink, "target");
  int total = 0;
  av_set(t, "total flow", av_int(0));
  int everything = 0;  // no flow can exceed what leaves the source
  for (int k = 0; k < net.edges; k++) {
    if (net.tail[k] == source) {
      everything += net.capacity[k];
    }
  }

  int phases = 0;
  while (find_levels(&net, source, sink)) {
    phases++;
    av_set(t, "phase", av_int(phases));
    // A blocking flow: keep sending along level-gaining paths until none is left.
    int sent = send_flow(&net, source, sink, everything);
    while (sent > 0) {
      total += sent;
      av_set(t, "total flow", av_int(total));
      sent = send_flow(&net, source, sink, everything);
    }
  }

  av_note(t, "The sink has no level: no path with room is left. The nodes with a level are the source's side of a "
             "minimum cut");
  bool *source_side = AV_NEW(bool, av_graph_size(g));
  for (int u = 0; u < av_graph_size(g); u++) {
    source_side[u] = net.level[u] != -1;
    if (source_side[u]) {
      av_graph_mark_node(g, u, "visited");
    }
  }
  int cut = 0;
  for (int k = 0; k < net.edges; k++) {
    if (source_side[net.tail[k]] && !source_side[net.head[k]]) {
      av_graph_mark_edge(g, net.tail[k], net.head[k], "target");
      cut += net.capacity[k];
    }
  }
  av_set(t, "cut capacity", av_int(cut));
  return (Result){total, net.flow, source_side, phases};
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  max_flow(g, t, (int)av_get_int(input, "source"), (int)av_get_int(input, "sink"));
}

ALGOVIZ_TOPIC("graphs/dinic-max-flow", run);

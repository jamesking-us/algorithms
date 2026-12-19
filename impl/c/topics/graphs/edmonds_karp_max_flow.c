// Edmonds-Karp maximum flow: keep pushing flow along the shortest path that still has room.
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
  AvGrid *table;
  int edges;
  int *tail;
  int *head;
  int *capacity;
  int *flow;
  AvInts *touching;  // the edges into and out of each node
} FlowNetwork;

static FlowNetwork make_network(AvGraph *g, AvTracer *t) {
  int m = av_graph_edge_count(g);
  static const char *const rows[] = {"flow", "limit"};
  FlowNetwork net = {g,
                     av_table(t, "edges", rows, 2, edge_names(g), m),
                     m,
                     AV_NEW(int, m),
                     AV_NEW(int, m),
                     AV_NEW(int, m),
                     AV_NEW(int, m),
                     AV_NEW(AvInts, av_graph_size(g))};
  for (int k = 0; k < m; k++) {
    AvEdge edge = av_graph_edge(g, k);
    net.tail[k] = edge.u;
    net.head[k] = edge.v;
    net.capacity[k] = (int)edge.weight;
  }
  for (int k = 0; k < m; k++) {
    av_grid_set(net.table, CAPACITY, k, net.capacity[k]);
    av_grid_set(net.table, FLOW, k, 0);
    av_graph_label_edge(g, net.tail[k], net.head[k], av_format("0/%d", net.capacity[k]));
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

// Breadth-first search using only edges with room.
// Returns, for every node reached, the edge it was reached by (-1 for the source and for
// nodes not reached). The search stops as soon as it reaches the sink.
static int *search(FlowNetwork *net, int source, int sink) {
  AvGraph *g = net->g;
  int *via = AV_NEW(int, av_graph_size(g));
  for (int v = 0; v < av_graph_size(g); v++) via[v] = -1;
  AvInts queue = {0};
  av_push(&queue, source);
  for (int next = 0; next < queue.len; next++) {
    int u = queue.items[next];
    for (int i = 0; i < net->touching[u].len; i++) {
      int k = net->touching[u].items[i];
      int v = other_end(net, k, u);
      if (room(net, k, u) > 0 && v != source && via[v] == -1) {
        av_graph_inspect(g, net->tail[k], net->head[k]);
        via[v] = k;
        av_push(&queue, v);
        if (v == sink) {
          return via;
        }
      }
    }
  }
  return via;
}

// Send `amount` more out of u along edge k. Against the edge's direction, that removes flow.
static void push(FlowNetwork *net, int k, int u, int amount) {
  AvGraph *g = net->g;
  net->flow[k] += net->tail[k] == u ? amount : -amount;
  av_grid_set(net->table, FLOW, k, net->flow[k]);
  av_graph_label_edge(g, net->tail[k], net->head[k], av_format("%d/%d", net->flow[k], net->capacity[k]));
  if (net->flow[k] == net->capacity[k]) {
    av_graph_mark_edge(g, net->tail[k], net->head[k], "rejected");  // full: no room left forwards
  } else if (net->flow[k] > 0) {
    av_graph_mark_edge(g, net->tail[k], net->head[k], "visited");
  } else {
    av_graph_mark_edge(g, net->tail[k], net->head[k], "idle");
  }
}

typedef struct {
  int total;          // the value of a maximum flow
  int *flow;          // the flow on each edge
  bool *source_side;  // which nodes are on the source's side of a minimum cut
} Result;

typedef struct {
  int edge;
  int from;  // the node the flow leaves
} Step;
typedef AV_VEC(Step) Steps;

static Result max_flow(AvGraph *g, AvTracer *t, int source, int sink) {
  FlowNetwork net = make_network(g, t);
  av_graph_mark_node(g, sink, "target");
  int total = 0;
  av_set(t, "total flow", av_int(0));

  int *via = search(&net, source, sink);
  Steps steps = {0};
  while (via[sink] != -1) {
    // Walk back from the sink to recover the path: each step is (edge, the node the flow leaves).
    steps.len = 0;
    int v = sink;
    while (v != source) {
      int u = other_end(&net, via[v], v);
      av_push(&steps, (Step){via[v], u});
      v = u;
    }
    for (int i = 0, j = steps.len - 1; i < j; i++, j--) {
      Step swap = steps.items[i];
      steps.items[i] = steps.items[j];
      steps.items[j] = swap;
    }

    int bottleneck = room(&net, steps.items[0].edge, steps.items[0].from);
    for (int s = 0; s < steps.len; s++) {
      int r = room(&net, steps.items[s].edge, steps.items[s].from);
      if (r < bottleneck) bottleneck = r;
    }
    for (int s = 0; s < steps.len; s++) {
      int k = steps.items[s].edge;
      av_graph_mark_edge(g, net.tail[k], net.head[k], "path");
    }
    av_set(t, "bottleneck", av_int(bottleneck));
    for (int s = 0; s < steps.len; s++) {
      int k = steps.items[s].edge;
      int u = steps.items[s].from;
      if (net.tail[k] != u) {
        av_notef(t, "The path runs backwards along %s → %s: %d of that edge's flow is sent another way",
                 av_graph_label(g, net.tail[k]), av_graph_label(g, net.head[k]), bottleneck);
      }
      push(&net, k, u, bottleneck);
    }
    total += bottleneck;
    av_set(t, "total flow", av_int(total));
    via = search(&net, source, sink);
  }

  av_note(t, "The search no longer reaches the sink. What it did reach is the source's side of a minimum cut");
  bool *source_side = AV_NEW(bool, av_graph_size(g));
  for (int u = 0; u < av_graph_size(g); u++) {
    source_side[u] = u == source || via[u] != -1;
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
  return (Result){total, net.flow, source_side};
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  max_flow(g, t, (int)av_get_int(input, "source"), (int)av_get_int(input, "sink"));
}

ALGOVIZ_TOPIC("graphs/edmonds-karp-max-flow", run);

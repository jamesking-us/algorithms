// Minimum-cost maximum flow: keep sending flow along the cheapest path that still has room.
#include "algoviz/topic.h"

// A directed graph whose edge weights are costs per unit of flow, with a capacity and a flow on each edge.
typedef struct {
  AvGraph *g;
  int edges;  // the number of capacities
  int *tail;
  int *head;
  int *cost;
  const int *capacity;
  int *flow;
} CostNetwork;

static CostNetwork new_cost_network(AvGraph *g, const int *capacity, int count) {
  CostNetwork net = {g, count, NULL, NULL, NULL, capacity, NULL};
  int m = av_graph_edge_count(g);
  net.tail = AV_NEW(int, m);
  net.head = AV_NEW(int, m);
  net.cost = AV_NEW(int, m);
  net.flow = AV_NEW(int, m);
  for (int k = 0; k < m; k++) {
    AvEdge edge = av_graph_edge(g, k);
    net.tail[k] = edge.u;
    net.head[k] = edge.v;
    net.cost[k] = (int)edge.weight;
    net.flow[k] = 0;
  }
  for (int k = 0; k < net.edges; k++) {
    av_graph_label_edge(g, net.tail[k], net.head[k], av_format("0/%d $%d", net.capacity[k], net.cost[k]));
  }
  return net;
}

// Write flow/capacity and the cost on edge k, and colour it by how full it is.
static void show(CostNetwork *net, int k) {
  av_graph_label_edge(net->g, net->tail[k], net->head[k],
                      av_format("%d/%d $%d", net->flow[k], net->capacity[k], net->cost[k]));
  if (net->flow[k] == net->capacity[k]) {
    av_graph_mark_edge(net->g, net->tail[k], net->head[k], "rejected");  // full: no room left forwards
  } else if (net->flow[k] > 0) {
    av_graph_mark_edge(net->g, net->tail[k], net->head[k], "visited");
  } else {
    av_graph_mark_edge(net->g, net->tail[k], net->head[k], "idle");
  }
}

// Bellman-Ford from the source over every direction that has room.
// Going forwards along an edge costs its cost; going backwards cancels flow and earns the
// cost back. Fills in each node's cost from the source (meaningful where `reached` is set), the
// edge it was reached by, and the node at the far end of that edge (-1 where there is none).
static void cheapest_paths(CostNetwork *net, int source, bool *reached, int *dist, int *via, int *came_from) {
  AvGraph *g = net->g;
  const int n = av_graph_size(g);
  for (int u = 0; u < n; u++) {
    if (reached[u]) {
      reached[u] = false;
      av_graph_clear_value(g, u);
    }
  }
  for (int u = 0; u < n; u++) {
    dist[u] = 0;
    via[u] = -1;
    came_from[u] = -1;
  }
  reached[source] = true;
  av_graph_set_value(g, source, 0);
  for (int round = 0; round < n - 1; round++) {
    bool changed = false;
    for (int k = 0; k < net->edges; k++) {
      for (int pass = 0; pass < 2; pass++) {
        bool forwards = pass == 0;
        int u = forwards ? net->tail[k] : net->head[k];
        int v = forwards ? net->head[k] : net->tail[k];
        int price = forwards ? net->cost[k] : -net->cost[k];
        int room = forwards ? net->capacity[k] - net->flow[k] : net->flow[k];
        if (room > 0 && reached[u] && (!reached[v] || dist[u] + price < dist[v])) {
          av_graph_inspect(g, net->tail[k], net->head[k]);
          reached[v] = true;
          dist[v] = dist[u] + price;
          via[v] = k;
          came_from[v] = u;
          av_graph_set_value(g, v, dist[v]);
          changed = true;
        }
      }
    }
    if (!changed) {
      break;
    }
  }
}

typedef struct {
  int total;  // the value of a maximum flow
  int spent;  // the least total cost of any maximum flow
  int *flow;  // the flow on each edge
} Result;

typedef struct {
  int edge;
  int from;  // the node the flow leaves
} Step;

static Result min_cost_max_flow(AvGraph *g, AvTracer *t, const int *capacity, int count, int source, int sink) {
  CostNetwork net = new_cost_network(g, capacity, count);
  const int n = av_graph_size(g);
  av_graph_mark_node(g, sink, "target");
  int total = 0;
  int spent = 0;
  av_set(t, "total flow", av_int(0));
  av_set(t, "total cost", av_int(0));
  bool *reached = AV_NEW(bool, n);
  int *dist = AV_NEW(int, n);
  int *via = AV_NEW(int, n);
  int *came_from = AV_NEW(int, n);

  cheapest_paths(&net, source, reached, dist, via, came_from);
  AV_VEC(Step) path = {0};
  while (reached[sink]) {
    // Walk back from the sink: each step is (edge, the node the flow leaves).
    path.len = 0;
    int v = sink;
    while (v != source) {
      av_push(&path, (Step){via[v], came_from[v]});
      v = came_from[v];
    }
    Step *steps = path.items;
    int length = path.len;
    for (int i = 0, j = length - 1; i < j; i++, j--) {
      Step swap = steps[i];
      steps[i] = steps[j];
      steps[j] = swap;
    }

    int bottleneck = -1;
    for (int s = 0; s < length; s++) {
      int k = steps[s].edge;
      int u = steps[s].from;
      int room = u == net.tail[k] ? net.capacity[k] - net.flow[k] : net.flow[k];
      if (bottleneck == -1 || room < bottleneck) {
        bottleneck = room;
      }
    }
    for (int s = 0; s < length; s++) {
      int k = steps[s].edge;
      av_graph_mark_edge(g, net.tail[k], net.head[k], "path");
    }
    av_set(t, "path cost", av_int(dist[sink]));
    av_set(t, "bottleneck", av_int(bottleneck));
    for (int s = 0; s < length; s++) {
      int k = steps[s].edge;
      int u = steps[s].from;
      if (net.tail[k] != u) {
        av_notef(t,
                 "The path runs backwards along %s → %s: %d of that edge's flow is taken off it, and its cost of %d a "
                 "unit is refunded",
                 av_graph_label(g, net.tail[k]), av_graph_label(g, net.head[k]), bottleneck, net.cost[k]);
        net.flow[k] -= bottleneck;
      } else {
        net.flow[k] += bottleneck;
      }
      show(&net, k);
    }
    total += bottleneck;
    spent += bottleneck * dist[sink];
    av_set(t, "total flow", av_int(total));
    av_set(t, "total cost", av_int(spent));
    cheapest_paths(&net, source, reached, dist, via, came_from);
  }

  av_note(t, "No path with room is left: the flow is as large as it can be, and no maximum flow costs less");
  return (Result){total, spent, net.flow};
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  const AvJson *capacity = av_get(input, "capacity");
  min_cost_max_flow(g, t, av_as_ints(capacity), av_len(capacity), (int)av_get_int(input, "source"),
                    (int)av_get_int(input, "sink"));
}

ALGOVIZ_TOPIC("graphs/min-cost-max-flow", run);

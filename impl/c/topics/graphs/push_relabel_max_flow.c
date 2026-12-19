// Push-relabel maximum flow: flood the network from a raised source, then let each node pass its surplus downhill.
#include "algoviz/topic.h"

enum { HEIGHT = 0, EXCESS = 1 };  // the two rows of the table

static const char **node_names(const AvGraph *g) {
  const char **names = AV_NEW(const char *, av_graph_size(g));
  for (int u = 0; u < av_graph_size(g); u++) {
    names[u] = av_graph_label(g, u);
  }
  return names;
}

// A directed graph whose edge weights are capacities, with a height and an excess at each node.
// The flow on an edge may leave a node holding more than it passes on: that surplus is its excess.
typedef struct {
  AvGraph *g;
  AvTracer *t;
  int edges;
  int *tail;
  int *head;
  int *capacity;
  int *flow;
  AvInts *touching;  // the edges into and out of each node
  int *height;
  int *excess;
  int *current;  // where each node resumes in its list of edges
  AvGrid *table;
  AvQueue *active;
  bool *queued;
  bool explained;  // whether the note about returning flow to the source has been shown
} Preflow;

static Preflow new_preflow(AvGraph *g, AvTracer *t) {
  const int n = av_graph_size(g);
  Preflow net = {0};
  net.g = g;
  net.t = t;
  net.touching = AV_NEW(AvInts, n);
  net.height = AV_NEW(int, n);
  net.excess = AV_NEW(int, n);
  net.current = AV_NEW(int, n);
  const char *rows[] = {"height", "excess"};
  net.table = av_table(t, "nodes", rows, 2, node_names(g), n);
  net.active = av_queue(t, "active", "g");
  net.queued = AV_NEW(bool, n);
  net.edges = av_graph_edge_count(g);
  net.tail = AV_NEW(int, net.edges);
  net.head = AV_NEW(int, net.edges);
  net.capacity = AV_NEW(int, net.edges);
  net.flow = AV_NEW(int, net.edges);
  for (int k = 0; k < net.edges; k++) {
    AvEdge edge = av_graph_edge(g, k);
    net.tail[k] = edge.u;
    net.head[k] = edge.v;
    net.capacity[k] = (int)edge.weight;
    net.flow[k] = 0;
  }
  for (int k = 0; k < net.edges; k++) {
    av_graph_label_edge(g, net.tail[k], net.head[k], av_format("0/%d", net.capacity[k]));
    av_push(&net.touching[net.tail[k]], k);
    av_push(&net.touching[net.head[k]], k);
  }
  for (int u = 0; u < n; u++) {
    av_grid_set(net.table, HEIGHT, u, 0);
    av_grid_set(net.table, EXCESS, u, 0);
  }
  return net;
}

static int other_end(const Preflow *net, int k, int u) { return net->tail[k] == u ? net->head[k] : net->tail[k]; }

// How much more can leave u along edge k: spare capacity forwards, or flow to cancel backwards.
static int room(const Preflow *net, int k, int u) {
  return net->tail[k] == u ? net->capacity[k] - net->flow[k] : net->flow[k];
}

// Move `amount` of u's excess along edge k. Against the edge's direction, that removes flow.
static void push(Preflow *net, int k, int u, int amount) {
  int v = other_end(net, k, u);
  net->flow[k] += net->tail[k] == u ? amount : -amount;
  av_graph_label_edge(net->g, net->tail[k], net->head[k], av_format("%d/%d", net->flow[k], net->capacity[k]));
  if (net->flow[k] == net->capacity[k]) {
    av_graph_mark_edge(net->g, net->tail[k], net->head[k], "rejected");  // full: no room left forwards
  } else if (net->flow[k] > 0) {
    av_graph_mark_edge(net->g, net->tail[k], net->head[k], "visited");
  } else {
    av_graph_mark_edge(net->g, net->tail[k], net->head[k], "idle");
  }
  net->excess[u] -= amount;
  av_grid_set(net->table, EXCESS, u, net->excess[u]);
  net->excess[v] += amount;
  av_grid_set(net->table, EXCESS, v, net->excess[v]);
}

static void set_height(Preflow *net, int u, int h) {
  net->height[u] = h;
  av_grid_set(net->table, HEIGHT, u, h);
  av_graph_set_value(net->g, u, h);
}

// Raise u to one above its lowest neighbour that it can still send to.
static void relabel(Preflow *net, int u) {
  int lowest = -1;
  for (int i = 0; i < net->touching[u].len; i++) {
    int k = net->touching[u].items[i];
    int v = other_end(net, k, u);
    if (room(net, k, u) > 0 && (lowest == -1 || net->height[v] < lowest)) {
      lowest = net->height[v];
    }
  }
  set_height(net, u, lowest + 1);
}

static void activate(Preflow *net, int v) {
  if (!net->queued[v]) {
    net->queued[v] = true;
    av_queue_push(net->active, v);
    av_graph_mark_node(net->g, v, "frontier");
  }
}

// Push u's excess downhill, one step at a time, raising u whenever nothing below it has room.
static void discharge(Preflow *net, int u, int source, int sink) {
  av_graph_mark_node(net->g, u, "active");
  while (net->excess[u] > 0) {
    if (net->current[u] == net->touching[u].len) {
      relabel(net, u);
      net->current[u] = 0;
      continue;
    }
    int k = net->touching[u].items[net->current[u]];
    int v = other_end(net, k, u);
    if (room(net, k, u) > 0) {
      av_graph_inspect(net->g, net->tail[k], net->head[k]);
      if (net->height[u] == net->height[v] + 1) {
        if (v == source && !net->explained) {
          net->explained = true;
          av_notef(net->t, "%s is higher than the source: its surplus goes back where it came from",
                   av_graph_label(net->g, u));
        }
        int spare = room(net, k, u);
        push(net, k, u, net->excess[u] < spare ? net->excess[u] : spare);
        if (v != source && v != sink) {
          activate(net, v);
        }
        continue;
      }
    }
    net->current[u]++;
  }
  av_graph_mark_node(net->g, u, "idle");
}

typedef struct {
  int total;          // the value of a maximum flow
  int *flow;          // the flow on each edge
  bool *source_side;  // which nodes are on the source's side of a minimum cut
} Result;

static Result max_flow(AvGraph *g, AvTracer *t, int source, int sink) {
  Preflow net = new_preflow(g, t);
  const int n = av_graph_size(g);
  av_graph_mark_node(g, sink, "target");
  for (int u = 0; u < n; u++) {
    av_graph_set_value(g, u, 0);
  }
  set_height(&net, source, n);
  for (int i = 0; i < net.touching[source].len; i++) {
    int k = net.touching[source].items[i];
    if (net.tail[k] == source) {
      push(&net, k, source, net.capacity[k]);  // fill every edge out of the source
      if (net.head[k] != sink) {
        activate(&net, net.head[k]);
      }
    }
  }

  while (!av_queue_empty(net.active)) {
    int u = av_queue_pop(net.active);
    net.queued[u] = false;
    discharge(&net, u, source, sink);
  }

  int total = net.excess[sink];
  av_set(t, "total flow", av_int(total));
  // Some height between 0 and n is empty, and flow never goes down more than one step:
  // nothing can cross that gap, so the nodes above it are the source's side of a minimum cut.
  int gap = 1;
  for (;;) {
    bool found = false;
    for (int u = 0; u < n; u++) {
      if (net.height[u] == gap) found = true;
    }
    if (!found) break;
    gap++;
  }
  av_notef(t, "No node has excess and none is at height %d. The nodes above that gap are the source's side of a minimum cut",
           gap);
  bool *source_side = AV_NEW(bool, n);
  for (int u = 0; u < n; u++) {
    source_side[u] = net.height[u] > gap;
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

ALGOVIZ_TOPIC("graphs/push-relabel-max-flow", run);

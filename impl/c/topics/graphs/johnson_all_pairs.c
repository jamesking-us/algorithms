// Johnson's algorithm: all-pairs shortest paths on a sparse graph, by making every weight non-negative and
// running Dijkstra from each node.
#include "algoviz/topic.h"

enum { W = 0, NEW_W = 1 };  // the two rows of the weights table

// Walk back from v along the edges that set each cost; after n steps the walk is inside the cycle.
static void mark_negative_cycle(AvGraph *g, int v, const int *parent) {
  int start = v;
  for (int step = 0; step < av_graph_size(g); step++) {
    start = parent[start];
  }
  int node = start;
  do {
    av_graph_mark_node(g, node, "path");
    av_graph_mark_edge(g, parent[node], node, "path");
    node = parent[node];
  } while (node != start);
}

// Bellman-Ford from the new node q: return h, the cost of the cheapest route from q to each node.
// Returns NULL if the graph has a negative cycle. q reaches every node, so every h is known.
static int *potentials(AvGraph *g, AvTracer *t, int q) {
  const int n = av_graph_size(g);
  int *h = AV_NEW(int, n);
  bool *reached = AV_NEW(bool, n);
  int *parent = AV_NEW(int, n);
  for (int v = 0; v < n; v++) parent[v] = -1;
  reached[q] = true;
  av_graph_set_value(g, q, 0);
  av_graph_mark_node(g, q, "active");

  for (int number = 1; number <= n; number++) {
    av_set(t, "pass", av_int(number));
    bool improved = false;
    for (int k = 0; k < av_graph_edge_count(g); k++) {
      AvEdge edge = av_graph_edge(g, k);
      const int weight = (int)edge.weight;
      av_graph_inspect(g, edge.u, edge.v);
      if (reached[edge.u] && (!reached[edge.v] || h[edge.u] + weight < h[edge.v])) {
        parent[edge.v] = edge.u;
        if (number == n) {
          // A cheapest route has at most n - 1 edges, so only a negative cycle explains this.
          mark_negative_cycle(g, edge.v, parent);
          av_note(t, "Negative cycle: every trip round it lowers the cost, so shortest paths do not exist");
          return NULL;
        }
        reached[edge.v] = true;
        h[edge.v] = h[edge.u] + weight;
        av_graph_set_value(g, edge.v, h[edge.v]);
        improved = true;
      }
    }
    if (!improved) {
      break;  // a whole pass changed nothing, so no later pass can either
    }
  }
  av_graph_mark_node(g, q, "rejected");  // q has done its work
  return h;
}

// Return the cost of the cheapest route from source to each node, or -1 where there is none.
// No weight may be negative.
static int *dijkstra(AvGraph *g, AvPriorityQueue *frontier, int source) {
  int *dist = AV_NEW(int, av_graph_size(g));
  bool *done = AV_NEW(bool, av_graph_size(g));
  for (int v = 0; v < av_graph_size(g); v++) dist[v] = -1;

  dist[source] = 0;
  av_graph_set_value(g, source, 0);
  av_graph_mark_node(g, source, "frontier");
  av_priority_queue_push(frontier, source, 0);

  while (!av_priority_queue_empty(frontier)) {
    int u = av_priority_queue_pop(frontier);
    if (done[u]) {
      continue;  // a stale entry: u was settled earlier by a cheaper route
    }
    done[u] = true;
    av_graph_mark_node(g, u, "active");
    for (int k = 0; k < av_graph_degree(g, u); k++) {
      int v = av_graph_neighbor(g, u, k);
      int candidate = dist[u] + (int)av_graph_weight(g, u, v);
      if (dist[v] == -1 || candidate < dist[v]) {
        dist[v] = candidate;
        av_graph_set_value(g, v, candidate);
        av_graph_mark_node(g, v, "frontier");
        av_priority_queue_push(frontier, v, candidate);
      }
    }
    av_graph_mark_node(g, u, "done");
  }
  return dist;
}

// The graph and one more node, which has an edge of weight 0 to every other node.
static AvJson *with_new_node(const AvJson *graph, const AvJson *new_node) {
  const AvJson *old_nodes = av_get(graph, "nodes");
  const int n = av_len(old_nodes);
  AvJson *spec = av_json_object();
  av_json_put(spec, "directed", av_bool(true));
  AvJson *nodes = av_json_put(spec, "nodes", av_json(av_json_array()));
  for (int v = 0; v < n; v++) {
    av_json_push(nodes, av_json(av_at(old_nodes, v)));
  }
  av_json_push(nodes, av_json(new_node));
  AvJson *edges = av_json_put(spec, "edges", av_json(av_json_array()));
  for (int v = 0; v < n; v++) {
    av_json_push(edges, av_int_list(((int[]){n, v, 0}), 3));
  }
  const AvJson *old_edges = av_get(graph, "edges");
  for (int k = 0; k < av_len(old_edges); k++) {
    av_json_push(edges, av_json(av_at(old_edges, k)));
  }
  return spec;
}

// Return the cost of the cheapest route from each node to each node, row by row (-1 where there is none:
// a real distance may be negative too, so *found_out says which exist).
// `graph` is a directed graph in the standard input shape; its weights may be negative.
// Returns NULL if it has a negative cycle.
static int *johnson(const AvJson *graph, const AvJson *new_node, AvTracer *t, bool **found_out) {
  const int n = av_len(av_get(graph, "nodes"));
  const AvJson *input_edges = av_get(graph, "edges");
  const int m = av_len(input_edges);
  AvEdge *edges = AV_NEW(AvEdge, m);
  for (int k = 0; k < m; k++) {
    const AvJson *edge = av_at(input_edges, k);
    edges[k] = (AvEdge){(int)av_at_int(edge, 0), (int)av_at_int(edge, 1), av_at_real(edge, 2)};
  }

  // 1. Add a node with an edge of weight 0 to every other node, and measure from it.
  AvGraph *g = av_graph(t, "g", with_new_node(graph, new_node), NULL);
  const int *h = potentials(g, t, n);
  if (h == NULL) {
    return NULL;
  }

  // 2. Reweight: an edge u → v gains h(u) and loses h(v). No weight is negative afterwards.
  bool all_zero = true;
  for (int v = 0; v < n; v++) {
    all_zero = all_zero && h[v] == 0;
  }
  if (all_zero) {
    av_note(t, "No edge is negative, so every h is 0 and reweighting changes nothing");
  }
  const char **names = AV_NEW(const char *, m);
  for (int k = 0; k < m; k++) {
    names[k] = av_format("%s→%s", av_graph_label(g, edges[k].u), av_graph_label(g, edges[k].v));
  }
  static const char *const rows[] = {"w", "w'"};
  AvGrid *weights = av_table(t, "weights", rows, 2, names, m);
  AvJson *new_edges = av_json_array();
  for (int k = 0; k < m; k++) {
    const int u = edges[k].u;
    const int v = edges[k].v;
    const int weight = (int)edges[k].weight;
    av_grid_set(weights, W, k, weight);
    av_grid_set(weights, NEW_W, k, weight + h[u] - h[v]);
    av_json_push(new_edges, av_int_list(((int[]){u, v, weight + h[u] - h[v]}), 3));
  }
  AvJson *spec = av_json_object();
  av_json_put(spec, "directed", av_bool(true));
  av_json_put(spec, "nodes", av_json(av_get(graph, "nodes")));
  av_json_put(spec, "edges", av_json(new_edges));
  AvGraph *reweighted = av_graph(t, "reweighted", spec, NULL);

  // 3. Dijkstra from every node of the reweighted graph, and take the change back out of each distance.
  AvPriorityQueue *frontier = av_priority_queue(t, "frontier", "reweighted");
  const char **labels = AV_NEW(const char *, n);
  for (int v = 0; v < n; v++) {
    labels[v] = av_graph_label(g, v);
  }
  AvGrid *dist = av_table(t, "dist", labels, n, labels, n);  // row: from, column: to
  int *result = AV_NEW(int, n * n);
  bool *found = AV_NEW(bool, n * n);
  bool *shown = AV_NEW(bool, n);
  for (int source = 0; source < n; source++) {
    av_set(t, "source", av_str(labels[source]));
    if (source == 1) {
      av_note(t, "The other sources run Dijkstra in the same way: from here on only its results are shown");
    }
    if (source >= 1) {
      av_pause(t);
    }
    const int *reached = dijkstra(reweighted, frontier, source);
    if (source >= 1) {
      av_resume(t);
      for (int v = 0; v < n; v++) {
        if (reached[v] != -1) {
          av_graph_set_value(reweighted, v, reached[v]);
          if (!shown[v]) {
            av_graph_mark_node(reweighted, v, "done");
          }
        } else if (shown[v]) {
          av_graph_clear_value(reweighted, v);
          av_graph_mark_node(reweighted, v, "idle");
        }
      }
    }
    if (source == 0) {
      av_note(t, "Every route from u to v changed by the same amount, h(u) − h(v). Take it back out: distance = "
                 "reweighted distance − h(u) + h(v)");
    }
    for (int v = 0; v < n; v++) {
      shown[v] = reached[v] != -1;
      if (reached[v] != -1) {
        found[source * n + v] = true;
        result[source * n + v] = reached[v] - h[source] + h[v];
        av_grid_set(dist, source, v, reached[v] - h[source] + h[v]);
      }
    }
  }
  *found_out = found;
  return result;
}

static void run(const AvJson *input, AvTracer *t) {
  bool *found;
  johnson(av_get(input, "graph"), av_get(input, "new_node"), t, &found);
}

ALGOVIZ_TOPIC("graphs/johnson-all-pairs", run);

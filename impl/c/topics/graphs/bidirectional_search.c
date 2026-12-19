// Bidirectional search: breadth-first search from both ends at once, until the two meet.
#include "algoviz/topic.h"

// One of the two searches: its queue, what it has reached, and how it got there.
typedef struct {
  AvQueue *queue;
  int *parent;
  int *dist;             // -1: not reached by this search
  const char *finished;  // the state its processed nodes are shown in
  int processed;         // how many nodes it has taken out of its queue
} Side;

static Side make_side(AvGraph *g, AvTracer *t, const char *name, int start, const char *finished_state) {
  Side side = {av_queue(t, name, "g"), AV_NEW(int, av_graph_size(g)), AV_NEW(int, av_graph_size(g)), finished_state, 0};
  for (int v = 0; v < av_graph_size(g); v++) {
    side.parent[v] = -1;
    side.dist[v] = -1;
  }
  side.dist[start] = 0;
  av_graph_set_value(g, start, 0);
  av_graph_mark_node(g, start, "frontier");
  av_queue_push(side.queue, start);
  return side;
}

// Process every node now in the queue: one whole layer.
// Returns whether this search touched a node of the other one, and the edge (*from, *to) on which it first did.
static bool expand_layer(AvGraph *g, Side *side, const Side *other, int *from, int *to) {
  for (int count = av_queue_size(side->queue); count > 0; count--) {
    int u = av_queue_pop(side->queue);
    side->processed++;
    av_graph_mark_node(g, u, "active");
    for (int k = 0; k < av_graph_degree(g, u); k++) {
      int v = av_graph_neighbor(g, u, k);
      if (other->dist[v] != -1) {
        *from = u;  // v belongs to the other search: the two have met
        *to = v;
        return true;
      }
      if (side->dist[v] == -1) {
        side->dist[v] = side->dist[u] + 1;
        side->parent[v] = u;
        av_graph_set_value(g, v, side->dist[v]);
        av_graph_mark_edge(g, u, v, "tree");
        av_graph_mark_node(g, v, "frontier");
        av_queue_push(side->queue, v);
      }
    }
    av_graph_mark_node(g, u, side->finished);
  }
  return false;
}

// The nodes from `node` back to where this search started.
static AvInts walk_back(const Side *side, int node) {
  AvInts nodes = {0};
  av_push(&nodes, node);
  while (side->parent[av_last(&nodes)] != -1) {
    int next = side->parent[av_last(&nodes)];
    av_push(&nodes, next);
  }
  return nodes;
}

// Return the nodes of a shortest path from source to target, or an empty list if there is none.
static AvInts bidirectional_search(AvGraph *g, AvTracer *t, int source, int target) {
  AvInts path = {0};
  if (source == target) {
    av_graph_mark_node(g, source, "path");
    av_push(&path, source);
    return path;
  }
  Side forward = make_side(g, t, "forward", source, "visited");
  Side backward = make_side(g, t, "backward", target, "done");

  bool met = false;
  int first = -1;
  int second = -1;
  Side *turn = &forward;
  Side *waiting = &backward;
  while (!met && !av_queue_empty(turn->queue) && !av_queue_empty(waiting->queue)) {
    met = expand_layer(g, turn, waiting, &first, &second);
    av_set(t, "nodes processed", av_int(forward.processed + backward.processed));
    Side *swap = turn;
    turn = waiting;
    waiting = swap;
  }
  if (!met) {
    av_note(t, "One search has nothing left to explore, so no path joins the two ends");
    return path;
  }

  // The meeting edge has one end in each search: a was reached from the source, b from the target.
  bool forward_found = forward.dist[first] != -1;
  int a = forward_found ? first : second;
  int b = forward_found ? second : first;
  AvInts from_source = walk_back(&forward, a);
  for (int k = from_source.len - 1; k >= 0; k--) av_push(&path, from_source.items[k]);
  AvInts to_target = walk_back(&backward, b);
  for (int k = 0; k < to_target.len; k++) av_push(&path, to_target.items[k]);
  av_notef(t, "The searches meet on edge %s – %s: %d + 1 + %d = %d edges", av_graph_label(g, a), av_graph_label(g, b),
           forward.dist[a], backward.dist[b], path.len - 1);
  for (int k = 0; k < path.len; k++) {
    av_graph_mark_node(g, path.items[k], "path");
    if (k + 1 < path.len) {
      av_graph_mark_edge(g, path.items[k], path.items[k + 1], "path");
    }
  }
  return path;
}

// How many nodes ordinary breadth-first search from the source takes out of its queue
// before it reaches the target, or before it gives up. Runs untraced, for comparison.
static int nodes_processed_by_plain_search(const AvGraph *g, int source, int target) {
  AvInts *adjacent = AV_NEW(AvInts, av_graph_size(g));
  for (int k = 0; k < av_graph_edge_count(g); k++) {
    AvEdge edge = av_graph_edge(g, k);
    av_push(&adjacent[edge.u], edge.v);
    av_push(&adjacent[edge.v], edge.u);
  }
  bool *seen = AV_NEW(bool, av_graph_size(g));
  seen[source] = true;
  AvInts queue = {0};
  av_push(&queue, source);
  int processed = 0;
  while (processed < queue.len && !seen[target]) {
    int u = queue.items[processed];
    processed++;
    for (int k = 0; k < adjacent[u].len; k++) {
      int v = adjacent[u].items[k];
      if (!seen[v]) {
        seen[v] = true;
        av_push(&queue, v);
      }
    }
  }
  return processed;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  int source = (int)av_get_int(input, "source");
  int target = (int)av_get_int(input, "target");
  bidirectional_search(g, t, source, target);
  int plain = nodes_processed_by_plain_search(g, source, target);
  av_notef(t, "Breadth-first search from %s alone would have processed %d nodes to learn the same",
           av_graph_label(g, source), plain);
}

ALGOVIZ_TOPIC("graphs/bidirectional-search", run);

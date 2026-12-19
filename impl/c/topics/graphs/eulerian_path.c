// Eulerian path: Hierholzer's algorithm walks until it is stuck, then backs up to pick up the edges it missed.
#include "algoviz/topic.h"

// Return the nodes of a walk that uses every edge exactly once, or NULL if there is no such walk.
static const int *eulerian_trail(AvGraph *g, AvTracer *t) {
  int n = av_graph_size(g);
  int m = av_graph_edge_count(g);
  AvEdge *ends = AV_NEW(AvEdge, m);
  AvInts *touching = AV_NEW(AvInts, n);  // the edges at each node
  for (int k = 0; k < m; k++) {
    AvEdge edge = av_graph_edge(g, k);
    av_push(&touching[edge.u], k);
    av_push(&touching[edge.v], k);
    ends[k] = edge;
  }

  // A walk enters and leaves a node in pairs of edges, so only its two ends may have an odd number.
  int *unused = AV_NEW(int, n);  // edges at each node that the walk has not used yet
  AvInts odd = {0};
  for (int u = 0; u < n; u++) {
    unused[u] = touching[u].len;
    av_graph_set_value(g, u, unused[u]);
    if (unused[u] % 2 == 1) {
      av_push(&odd, u);
    }
  }
  for (int k = 0; k < odd.len; k++) {
    av_graph_mark_node(g, odd.items[k], "target");
  }
  av_set(t, "odd nodes", av_int(odd.len));
  if (odd.len > 2) {
    av_notef(t,
             "%d nodes have an odd number of edges. A walk uses up the edges of every node it passes through two at "
             "a time, so only its two ends can be odd: no walk uses every edge once",
             odd.len);
    return NULL;
  }
  int start = 0;
  if (odd.len == 2) {
    av_notef(t, "Two nodes are odd, so the walk must start at one and end at the other. Start at %s",
             av_graph_label(g, odd.items[0]));
    start = odd.items[0];
  } else {
    av_note(t, "No node is odd, so the walk can start anywhere and will end where it started");
    while (start < n - 1 && unused[start] == 0) {
      start++;
    }
  }

  bool *used = AV_NEW(bool, m);
  int *looked = AV_NEW(int, n);  // how many of each node's edges the walk has already looked at
  AvStack *stack = av_stack(t, "stack", "g");
  AvList *trail = av_list(t, "trail", "g");
  av_stack_push(stack, start);
  av_graph_mark_node(g, start, "active");
  while (!av_stack_empty(stack)) {
    int u = av_stack_top(stack);
    while (looked[u] < touching[u].len && used[touching[u].items[looked[u]]]) {
      looked[u]++;
    }
    if (looked[u] < touching[u].len) {
      // Walk on along an unused edge.
      int k = touching[u].items[looked[u]];
      int v = ends[k].u == u ? ends[k].v : ends[k].u;
      used[k] = true;
      av_graph_mark_edge(g, u, v, "tree");
      unused[u]--;
      av_graph_set_value(g, u, unused[u]);
      unused[v]--;
      av_graph_set_value(g, v, unused[v]);
      av_graph_mark_node(g, u, "frontier");
      av_stack_push(stack, v);
      av_graph_mark_node(g, v, "active");
    } else {
      // Stuck: every edge here is used, so this node's place in the trail is settled.
      av_stack_pop(stack);
      av_graph_mark_node(g, u, "done");
      if (!av_list_empty(trail)) {
        av_graph_mark_edge(g, av_list_get(trail, av_list_size(trail) - 1), u, "path");
      }
      av_list_append(trail, u);
    }
  }

  if (av_list_size(trail) != m + 1) {
    av_note(t, "The walk is over but some edges were never reached: the graph is in separate pieces, so no walk "
               "uses them all");
    return NULL;
  }
  return av_list_values(trail);
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  eulerian_trail(g, t);
}

ALGOVIZ_TOPIC("graphs/eulerian-path", run);

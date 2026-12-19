// Bipartite check: try to split the nodes into two sides so that every edge crosses between them.
#include "algoviz/topic.h"

// If the graph is bipartite, side[u] is 0 or 1 and cycle is empty. Otherwise cycle lists the
// nodes of a cycle of odd length, which proves that no split exists.
typedef struct {
  int *side;
  AvInts cycle;
} Result;

// Two nodes on the same side are at the same depth: climb from both until the climbs meet.
static AvInts odd_cycle(AvGraph *g, const int *parent, int u, int v) {
  AvInts up_from_u = {0};
  AvInts up_from_v = {0};
  av_push(&up_from_u, u);
  av_push(&up_from_v, v);
  av_graph_mark_edge(g, u, v, "path");
  while (u != v) {
    av_graph_mark_edge(g, u, parent[u], "path");
    av_graph_mark_edge(g, v, parent[v], "path");
    u = parent[u];
    v = parent[v];
    av_push(&up_from_u, u);
    av_push(&up_from_v, v);
  }
  up_from_v.len--;  // the meeting point is already at the end of the other climb
  for (int k = up_from_v.len - 1; k >= 0; k--) av_push(&up_from_u, up_from_v.items[k]);
  return up_from_u;
}

// Two-colour an undirected graph breadth-first, one connected component at a time.
static Result bipartite_check(AvGraph *g, AvTracer *t) {
  int *side = AV_NEW(int, av_graph_size(g));
  int *parent = AV_NEW(int, av_graph_size(g));
  for (int v = 0; v < av_graph_size(g); v++) {
    side[v] = -1;
    parent[v] = -1;
  }
  AvQueue *queue = av_queue(t, "queue", "g");

  for (int start = 0; start < av_graph_size(g); start++) {
    if (side[start] != -1) {
      continue;  // already coloured as part of an earlier component
    }
    side[start] = 0;
    av_graph_set_value(g, start, 0);
    av_graph_mark_node(g, start, "frontier");
    av_queue_push(queue, start);
    while (!av_queue_empty(queue)) {
      int u = av_queue_pop(queue);
      av_graph_mark_node(g, u, "active");
      for (int k = 0; k < av_graph_degree(g, u); k++) {
        int v = av_graph_neighbor(g, u, k);
        if (side[v] == -1) {
          side[v] = 1 - side[u];  // a neighbour must go on the other side
          parent[v] = u;
          av_graph_set_value(g, v, side[v]);
          av_graph_mark_edge(g, u, v, "tree");
          av_graph_mark_node(g, v, "frontier");
          av_queue_push(queue, v);
        } else if (side[v] == side[u]) {
          AvInts cycle = odd_cycle(g, parent, u, v);
          av_notef(t, "%s and %s are joined but on the same side: not bipartite", av_graph_label(g, u),
                   av_graph_label(g, v));
          return (Result){side, cycle};
        }
      }
      av_graph_mark_node(g, u, "visited");
    }
  }

  av_note(t, "Every edge joins side 0 to side 1: the graph is bipartite");
  return (Result){side, {0}};
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  bipartite_check(g, t);
}

ALGOVIZ_TOPIC("graphs/bipartite-check", run);

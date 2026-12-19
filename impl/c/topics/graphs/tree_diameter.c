// Tree diameter: the longest path in a tree, found with two searches. The node farthest from anywhere is one end of it.
#include "algoviz/topic.h"

typedef struct {
  int far;        // the farthest node
  int *distance;  // every node's distance from the start
  int *parent;    // every node's parent on its path from the start
} Search;

// Breadth-first search of the tree from start, adding up edge weights along the way.
//
// Returns the farthest node (the first in node order if several tie), every node's distance and
// every node's parent on its path from start. In a tree each node has exactly one such path, so
// the first distance found for a node is its only one.
static Search farthest(AvGraph *g, AvQueue *queue, int start) {
  const int n = av_graph_size(g);
  int *distance = AV_NEW(int, n);
  int *parent = AV_NEW(int, n);
  for (int v = 0; v < n; v++) {
    distance[v] = -1;
    parent[v] = -1;
  }
  distance[start] = 0;
  av_graph_set_value(g, start, 0);
  av_graph_mark_node(g, start, "pivot");
  av_queue_push(queue, start);
  while (!av_queue_empty(queue)) {
    int u = av_queue_pop(queue);
    if (u != start) {
      av_graph_mark_node(g, u, "visited");
    }
    for (int k = 0; k < av_graph_degree(g, u); k++) {
      int v = av_graph_neighbor(g, u, k);
      if (distance[v] == -1) {
        distance[v] = distance[u] + (int)av_graph_weight(g, u, v);
        parent[v] = u;
        av_graph_set_value(g, v, distance[v]);
        av_graph_mark_edge(g, u, v, "tree");
        av_graph_mark_node(g, v, "frontier");
        av_queue_push(queue, v);
      }
    }
  }
  int far = start;
  for (int v = 0; v < n; ++v) {
    if (distance[v] > distance[far]) {
      far = v;
    }
  }
  av_graph_mark_node(g, far, "target");
  return (Search){far, distance, parent};
}

// Return the length of the longest path in the tree and fill in the path itself, as a list of nodes.
static int tree_diameter(AvGraph *g, AvTracer *t, int start, AvInts *path) {
  AvQueue *queue = av_queue(t, "queue", "g");
  Search first = farthest(g, queue, start);
  int end = first.far;
  av_notef(t, "%s is farthest from %s, so it is one end of a longest path. Search again from %s", av_graph_label(g, end),
           av_graph_label(g, start), av_graph_label(g, end));
  for (int v = 0; v < av_graph_size(g); ++v) {
    av_graph_clear_value(g, v);
    if (v != end) {
      av_graph_mark_node(g, v, "idle");
    }
    if (first.parent[v] != -1) {
      av_graph_mark_edge(g, first.parent[v], v, "idle");
    }
  }

  Search second = farthest(g, queue, end);
  int other = second.far;
  av_push(path, other);
  av_graph_mark_node(g, other, "path");
  while (av_last(path) != end) {
    int v = av_last(path);
    av_graph_mark_edge(g, second.parent[v], v, "path");
    av_graph_mark_node(g, second.parent[v], "path");
    av_push(path, second.parent[v]);
  }
  av_set(t, "diameter", av_int(second.distance[other]));
  return second.distance[other];
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "pivot", "Start");
  av_legend(t, "target", "Farthest");
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  AvInts path = {0};
  tree_diameter(g, t, (int)av_get_int(input, "start"), &path);
}

ALGOVIZ_TOPIC("graphs/tree-diameter", run);

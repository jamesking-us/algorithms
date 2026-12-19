// Kruskal's algorithm: build a minimum spanning tree from the cheapest edges that close no cycle.
#include "algoviz/topic.h"

// Return the root of x's tree, pointing everything on the way straight at it.
static int find(int *leader, int x) {
  if (leader[x] != x) {
    leader[x] = find(leader, leader[x]);
  }
  return leader[x];
}

// Join the trees rooted at a and b, hanging the smaller under the larger.
// (The usual name is "union", which is a reserved word in C.)
static void unite(int *leader, int *size, int a, int b) {
  if (size[a] < size[b]) {
    int swap = a;
    a = b;
    b = swap;
  }
  leader[b] = a;
  size[a] += size[b];
}

typedef struct {
  double weight;
  int index;
} ByWeight;

static int compare_weight(const void *a, const void *b) {
  double x = ((const ByWeight *)a)->weight;
  double y = ((const ByWeight *)b)->weight;
  return (x > y) - (x < y);  // av_sort is stable: ties keep input order
}

typedef AV_VEC(AvEdge) Edges;

// Return the edges of a minimum spanning forest, in the order they were chosen.
static Edges kruskal(AvGraph *g, AvTracer *t) {
  int m = av_graph_edge_count(g);
  ByWeight *by_weight = AV_NEW(ByWeight, m);
  for (int k = 0; k < m; k++) {
    by_weight[k] = (ByWeight){av_graph_edge(g, k).weight, k};
  }
  av_sort(by_weight, m, sizeof by_weight[0], compare_weight);
  int *leader = AV_NEW(int, av_graph_size(g));  // union-find: follow leader[] upwards to reach a tree's root
  int *size = AV_NEW(int, av_graph_size(g));
  for (int v = 0; v < av_graph_size(g); v++) {
    leader[v] = v;
    size[v] = 1;
  }
  Edges chosen = {0};
  double total = 0;

  for (int i = 0; i < m; i++) {
    AvEdge edge = av_graph_edge(g, by_weight[i].index);
    int u = edge.u;
    int v = edge.v;
    av_graph_inspect(g, u, v);
    int root_u = find(leader, u);
    int root_v = find(leader, v);
    if (root_u == root_v) {
      av_graph_mark_edge(g, u, v, "rejected");  // u and v are already joined: this edge would close a cycle
      continue;
    }
    unite(leader, size, root_u, root_v);
    av_push(&chosen, edge);
    av_graph_mark_edge(g, u, v, "tree");
    total += edge.weight;
    av_set(t, "total weight", av_real(total));
  }
  return chosen;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  kruskal(g, t);
}

ALGOVIZ_TOPIC("graphs/kruskal", run);

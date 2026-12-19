// Borůvka's algorithm: in every round, each component of the forest takes its cheapest edge to another component.
#include "algoviz/topic.h"

// Return the root of x's tree, pointing everything on the way straight at it.
static int find(int *leader, int x) {
  if (leader[x] != x) {
    leader[x] = find(leader, leader[x]);
  }
  return leader[x];
}

// Join the trees rooted at a and b, hanging the smaller under the larger.
static void unite(int *leader, int *size, int a, int b) {
  if (size[a] < size[b]) {
    int swap = a;
    a = b;
    b = swap;
  }
  leader[b] = a;
  size[a] += size[b];
}

typedef AV_VEC(AvEdge) Edges;

// Return the edges of a minimum spanning forest, in the order they were added; set *rounds_out to the number
// of rounds.
static Edges boruvka(AvGraph *g, AvTracer *t, int *rounds_out) {
  const int n = av_graph_size(g);
  const int m = av_graph_edge_count(g);
  AvEdge *edges = AV_NEW(AvEdge, m);
  for (int k = 0; k < m; ++k) {
    edges[k] = av_graph_edge(g, k);
  }
  int *leader = AV_NEW(int, n);  // union-find: follow leader[] upwards to reach a component's root
  int *size = AV_NEW(int, n);
  for (int x = 0; x < n; ++x) {
    leader[x] = x;
    size[x] = 1;
  }
  bool *settled = AV_NEW(bool, m);  // in the forest, or known to have both ends in one component
  Edges chosen = {0};
  double total = 0;
  int components = n;
  int rounds = 0;
  av_set(t, "components", av_int(components));

  int *cheapest = AV_NEW(int, n);  // for each component's root, its cheapest edge out so far
  int *picks = AV_NEW(int, m);     // how many components have each edge as their cheapest
  while (components > 1) {
    ++rounds;
    av_set(t, "round", av_int(rounds));
    for (int x = 0; x < n; ++x) cheapest[x] = -1;
    for (int k = 0; k < m; ++k) picks[k] = 0;
    for (int k = 0; k < m; ++k) {
      if (settled[k]) {
        continue;
      }
      const AvEdge edge = edges[k];
      av_graph_inspect(g, edge.u, edge.v);
      int root_u = find(leader, edge.u);
      int root_v = find(leader, edge.v);
      if (root_u == root_v) {
        settled[k] = true;
        av_graph_mark_edge(g, edge.u, edge.v, "rejected");  // both ends are in one component now: never useful again
        continue;
      }
      const int roots[2] = {root_u, root_v};
      for (int r = 0; r < 2; r++) {
        int root = roots[r];
        int best = cheapest[root];
        // Edges come in input order, so on equal weights the earlier edge stays: every component breaks ties alike.
        if (best == -1 || edge.weight < edges[best].weight) {
          if (best != -1) {
            --picks[best];
            if (picks[best] == 0) {
              av_graph_mark_edge(g, edges[best].u, edges[best].v, "idle");
            }
          }
          cheapest[root] = k;
          ++picks[k];
          if (picks[k] == 1) {
            av_graph_mark_edge(g, edge.u, edge.v, "frontier");
          }
        }
      }
    }

    bool none = true;
    for (int x = 0; x < n; ++x) {
      if (cheapest[x] != -1) none = false;
    }
    if (none) {
      av_notef(t, "No edge leaves any component: the graph is in %d pieces, and each now has a spanning tree",
               components);
      break;
    }
    for (int root = 0; root < n; ++root) {
      int k = cheapest[root];
      if (k == -1) {
        continue;
      }
      const AvEdge edge = edges[k];
      int root_u = find(leader, edge.u);
      int root_v = find(leader, edge.v);
      if (root_u == root_v) {
        continue;  // the component at the other end picked this edge too, and it is already in
      }
      unite(leader, size, root_u, root_v);
      settled[k] = true;
      av_push(&chosen, edge);
      av_graph_mark_edge(g, edge.u, edge.v, "tree");
      total += edge.weight;
      av_set(t, "total weight", av_real(total));
      --components;
      av_set(t, "components", av_int(components));
    }
  }
  *rounds_out = rounds;
  return chosen;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  int rounds;
  boruvka(g, t, &rounds);
}

ALGOVIZ_TOPIC("graphs/boruvka", run);

// Borůvka's algorithm: in every round, each component of the forest takes its cheapest edge to another component.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return the root of x's tree, pointing everything on the way straight at it.
int find(std::vector<int>& leader, int x) {
  if (leader[x] != x) {
    leader[x] = find(leader, leader[x]);
  }
  return leader[x];
}

// Join the trees rooted at a and b, hanging the smaller under the larger.
void unite(std::vector<int>& leader, std::vector<int>& size, int a, int b) {
  if (size[a] < size[b]) {
    std::swap(a, b);
  }
  leader[b] = a;
  size[a] += size[b];
}

// Return the edges of a minimum spanning forest, in the order they were added, and the number of rounds.
std::pair<std::vector<Edge>, int> boruvka(TracedGraph& g, Tracer& t) {
  const std::vector<Edge> edges = g.edges();
  const int m = static_cast<int>(edges.size());
  std::vector<int> leader(g.size());  // union-find: follow leader[] upwards to reach a component's root
  for (int x = 0; x < g.size(); ++x) {
    leader[x] = x;
  }
  std::vector<int> size(g.size(), 1);
  std::vector<bool> settled(m, false);  // in the forest, or known to have both ends in one component
  std::vector<Edge> chosen;
  double total = 0;
  int components = g.size();
  int rounds = 0;
  t.set("components", components);

  while (components > 1) {
    ++rounds;
    t.set("round", rounds);
    std::vector<int> cheapest(g.size(), -1);  // for each component's root, its cheapest edge out so far
    std::vector<int> picks(m, 0);  // how many components have each edge as their cheapest
    for (int k = 0; k < m; ++k) {
      if (settled[k]) {
        continue;
      }
      const Edge& edge = edges[k];
      g.inspect(edge.u, edge.v);
      int root_u = find(leader, edge.u);
      int root_v = find(leader, edge.v);
      if (root_u == root_v) {
        settled[k] = true;
        g.mark_edge(edge.u, edge.v, "rejected");  // both ends are in one component now: never useful again
        continue;
      }
      for (int root : {root_u, root_v}) {
        int best = cheapest[root];
        // Edges come in input order, so on equal weights the earlier edge stays: every component breaks ties alike.
        if (best == -1 || edge.weight < edges[best].weight) {
          if (best != -1) {
            --picks[best];
            if (picks[best] == 0) {
              g.mark_edge(edges[best].u, edges[best].v, "idle");
            }
          }
          cheapest[root] = k;
          ++picks[k];
          if (picks[k] == 1) {
            g.mark_edge(edge.u, edge.v, "frontier");
          }
        }
      }
    }

    if (std::all_of(cheapest.begin(), cheapest.end(), [](int best) { return best == -1; })) {
      t.note("No edge leaves any component: the graph is in " + std::to_string(components) +
             " pieces, and each now has a spanning tree");
      break;
    }
    for (int root = 0; root < g.size(); ++root) {
      int k = cheapest[root];
      if (k == -1) {
        continue;
      }
      const Edge& edge = edges[k];
      int root_u = find(leader, edge.u);
      int root_v = find(leader, edge.v);
      if (root_u == root_v) {
        continue;  // the component at the other end picked this edge too, and it is already in
      }
      unite(leader, size, root_u, root_v);
      settled[k] = true;
      chosen.push_back(edge);
      g.mark_edge(edge.u, edge.v, "tree");
      total += edge.weight;
      t.set("total weight", total);
      --components;
      t.set("components", components);
    }
  }
  return {chosen, rounds};
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  boruvka(g, t);
}

ALGOVIZ_TOPIC("graphs/boruvka", run)

}  // namespace

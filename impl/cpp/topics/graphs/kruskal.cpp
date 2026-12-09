// Kruskal's algorithm: build a minimum spanning tree from the cheapest edges that close no cycle.
#include <algorithm>
#include <numeric>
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
// (The usual name is "union", which is a reserved word in C++.)
void unite(std::vector<int>& leader, std::vector<int>& size, int a, int b) {
  if (size[a] < size[b]) {
    std::swap(a, b);
  }
  leader[b] = a;
  size[a] += size[b];
}

// Return the edges of a minimum spanning forest, in the order they were chosen.
std::vector<Edge> kruskal(TracedGraph& g, Tracer& t) {
  const std::vector<Edge>& edges = g.edges();
  std::vector<int> by_weight(edges.size());
  std::iota(by_weight.begin(), by_weight.end(), 0);
  std::sort(by_weight.begin(), by_weight.end(), [&edges](int a, int b) {
    return edges[a].weight != edges[b].weight ? edges[a].weight < edges[b].weight : a < b;  // ties keep input order
  });
  std::vector<int> leader(g.size());  // union-find: follow leader[] upwards to reach a tree's root
  std::iota(leader.begin(), leader.end(), 0);
  std::vector<int> size(g.size(), 1);
  std::vector<Edge> chosen;
  double total = 0;

  for (int k : by_weight) {
    const auto& [u, v, weight] = edges[k];
    g.inspect(u, v);
    int root_u = find(leader, u);
    int root_v = find(leader, v);
    if (root_u == root_v) {
      g.mark_edge(u, v, "rejected");  // u and v are already joined: this edge would close a cycle
      continue;
    }
    unite(leader, size, root_u, root_v);
    chosen.push_back(edges[k]);
    g.mark_edge(u, v, "tree");
    total += weight;
    t.set("total weight", total);
  }
  return chosen;
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  kruskal(g, t);
}

ALGOVIZ_TOPIC("graphs/kruskal", run)

}  // namespace

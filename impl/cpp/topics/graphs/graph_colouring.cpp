// Graph colouring: give each node the smallest colour no neighbour has, and see how much the order matters.
#include <algorithm>
#include <numeric>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Colour the nodes one at a time in the given order. Colours are numbered from 1.
// Returns the colour of each node. `name` labels the order on screen.
std::vector<int> greedy_colouring(TracedGraph& g, Tracer& t, const std::vector<int>& order, const std::string& name) {
  std::vector<int> colour(g.size(), 0);  // 0: not coloured yet
  int used = 0;
  // taken_by[c] == u means a neighbour of u has colour c. One vector serves every node without being cleared.
  std::vector<int> taken_by(g.size() + 2, -1);
  TracedList coloured = t.list(name, "g");
  for (int u : order) {
    g.mark_node(u, "active");
    for (int v : g.neighbors(u)) {
      taken_by[colour[v]] = u;
    }
    int c = 1;
    while (taken_by[c] == u) {
      c++;
    }
    colour[u] = c;
    g.set_value(u, c);
    g.mark_node(u, "done");
    coloured.append(u);
    if (c > used) {
      used = c;
      t.set("colours, " + name, used);
    }
  }
  return colour;
}

// The nodes sorted by how many neighbours they have, most first. Ties keep their numbering.
std::vector<int> largest_degree_first(const TracedGraph& g) {
  std::vector<int> degree(g.size(), 0);
  for (const Edge& edge : g.edges()) {
    degree[edge.u]++;
    degree[edge.v]++;
  }
  std::vector<int> order(g.size());
  std::iota(order.begin(), order.end(), 0);
  std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return degree[a] > degree[b]; });
  return order;
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  greedy_colouring(g, t, input["order"].as_int_vector(), "given order");

  t.note("The same graph again, this time colouring the nodes with the most neighbours first");
  for (int u = 0; u < g.size(); u++) {
    g.clear_value(u);
    g.mark_node(u, "idle");
  }
  greedy_colouring(g, t, largest_degree_first(g), "degree order");
}

ALGOVIZ_TOPIC("graphs/graph-colouring", run)

}  // namespace

// Depth-first search: follow one route as far as it goes, then back up and try the next.
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

void visit(TracedGraph& g, Tracer& t, int u, std::vector<bool>& visited, TracedList& order) {
  t.enter("visit", {{"node", g.label(u)}});
  visited[u] = true;
  order.append(u);
  g.set_value(u, order.size());
  g.mark_node(u, "active");
  for (int v : g.neighbors(u)) {
    if (!visited[v]) {
      g.mark_edge(u, v, "tree");
      visit(g, t, v, visited, order);
    }
  }
  g.mark_node(u, "visited");
  t.exit();
}

// Return the nodes that can be reached from source, in the order they were discovered.
std::vector<int> depth_first_search(TracedGraph& g, Tracer& t, int source) {
  std::vector<bool> visited(g.size(), false);
  TracedList order = t.list("order", "g");
  visit(g, t, source, visited, order);
  return order.to_vector();
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  depth_first_search(g, t, static_cast<int>(input["source"].as_int()));
}

ALGOVIZ_TOPIC("graphs/depth-first-search", run)

}  // namespace

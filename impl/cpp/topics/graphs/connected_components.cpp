// Connected components: split an undirected graph into its separate pieces.
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return the component number of each node. Components are numbered from 1 as they are found.
std::vector<int> connected_components(TracedGraph& g, Tracer& t) {
  std::vector<int> component(g.size(), 0);  // 0 means not reached yet
  int count = 0;
  TracedQueue queue = t.queue("queue", "g");

  for (int start = 0; start < g.size(); ++start) {
    if (component[start] != 0) {
      continue;  // already part of an earlier component
    }
    ++count;
    t.set("components", count);
    component[start] = count;
    g.set_value(start, count);
    g.mark_node(start, "frontier");
    queue.push(start);

    while (!queue.empty()) {
      int u = queue.pop();
      g.mark_node(u, "active");
      for (int v : g.neighbors(u)) {
        if (component[v] == 0) {
          component[v] = count;
          g.set_value(v, count);
          g.mark_edge(u, v, "tree");
          g.mark_node(v, "frontier");
          queue.push(v);
        }
      }
      g.mark_node(u, "visited");
    }
  }
  return component;
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  connected_components(g, t);
}

ALGOVIZ_TOPIC("graphs/connected-components", run)

}  // namespace

// Strongly connected components (Kosaraju's algorithm): two depth-first passes.
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// First pass: ordinary depth-first search that stacks each node at the moment it finishes.
void explore(TracedGraph& g, Tracer& t, int u, std::vector<bool>& visited, TracedStack& finished) {
  t.enter("explore", {{"node", g.label(u)}});
  visited[u] = true;
  g.mark_node(u, "active");
  for (int v : g.neighbors(u)) {
    if (!visited[v]) {
      explore(g, t, v, visited, finished);
    }
  }
  g.mark_node(u, "visited");
  finished.push(u);
  t.exit();
}

// Second pass: walk edges backwards from u, gathering every unassigned node that can reach it.
void collect(TracedGraph& g, Tracer& t, int u, int number, const std::vector<std::vector<int>>& incoming,
             std::vector<int>& component) {
  t.enter("collect", {{"node", g.label(u)}});
  component[u] = number;
  g.set_value(u, number);
  g.mark_node(u, "done");
  for (int p : incoming[u]) {
    g.inspect(p, u);
    if (component[p] == 0) {
      g.mark_edge(p, u, "tree");
      collect(g, t, p, number, incoming, component);
    } else if (component[p] != number) {
      g.mark_edge(p, u, "rejected");  // p is in an earlier component: this edge runs between two
    }
  }
  t.exit();
}

// Return the component number of each node. Components are numbered from 1 as they are found.
std::vector<int> strongly_connected_components(TracedGraph& g, Tracer& t) {
  std::vector<std::vector<int>> incoming(g.size());  // the graph with every edge reversed
  for (const Edge& edge : g.edges()) {
    incoming[edge.v].push_back(edge.u);
  }
  TracedStack finished = t.stack("finished", "g");

  t.set("pass", 1);
  std::vector<bool> visited(g.size(), false);
  for (int start = 0; start < g.size(); ++start) {
    if (!visited[start]) {
      explore(g, t, start, visited, finished);
    }
  }

  t.set("pass", 2);
  std::vector<int> component(g.size(), 0);  // 0 means not assigned yet
  int count = 0;
  while (!finished.empty()) {
    int root = finished.pop();
    if (component[root] == 0) {
      ++count;
      t.set("components", count);
      collect(g, t, root, count, incoming, component);
    }
  }
  return component;
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  strongly_connected_components(g, t);
}

ALGOVIZ_TOPIC("graphs/strongly-connected-components", run)

}  // namespace

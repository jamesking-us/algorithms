// Tree diameter: the longest path in a tree, found with two searches. The node farthest from anywhere is one end of it.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

struct Search {
  int far;                    // the farthest node
  std::vector<int> distance;  // every node's distance from the start
  std::vector<int> parent;    // every node's parent on its path from the start
};

// Breadth-first search of the tree from start, adding up edge weights along the way.
//
// Returns the farthest node (the first in node order if several tie), every node's distance and
// every node's parent on its path from start. In a tree each node has exactly one such path, so
// the first distance found for a node is its only one.
Search farthest(TracedGraph& g, TracedQueue& queue, int start) {
  const int n = g.size();
  std::vector<int> distance(n, -1);
  std::vector<int> parent(n, -1);
  distance[start] = 0;
  g.set_value(start, 0);
  g.mark_node(start, "pivot");
  queue.push(start);
  while (!queue.empty()) {
    int u = queue.pop();
    if (u != start) {
      g.mark_node(u, "visited");
    }
    for (int v : g.neighbors(u)) {
      if (distance[v] == -1) {
        distance[v] = distance[u] + static_cast<int>(g.weight(u, v));
        parent[v] = u;
        g.set_value(v, distance[v]);
        g.mark_edge(u, v, "tree");
        g.mark_node(v, "frontier");
        queue.push(v);
      }
    }
  }
  int far = start;
  for (int v = 0; v < n; ++v) {
    if (distance[v] > distance[far]) {
      far = v;
    }
  }
  g.mark_node(far, "target");
  return {far, distance, parent};
}

// Return the length of the longest path in the tree and the path itself, as a list of nodes.
std::pair<int, std::vector<int>> tree_diameter(TracedGraph& g, Tracer& t, int start) {
  TracedQueue queue = t.queue("queue", "g");
  Search first = farthest(g, queue, start);
  int end = first.far;
  t.note(g.label(end) + " is farthest from " + g.label(start) + ", so it is one end of a longest path. Search again from " +
         g.label(end));
  for (int v = 0; v < g.size(); ++v) {
    g.clear_value(v);
    if (v != end) {
      g.mark_node(v, "idle");
    }
    if (first.parent[v] != -1) {
      g.mark_edge(first.parent[v], v, "idle");
    }
  }

  Search second = farthest(g, queue, end);
  int other = second.far;
  std::vector<int> path{other};
  g.mark_node(other, "path");
  while (path.back() != end) {
    int v = path.back();
    g.mark_edge(second.parent[v], v, "path");
    g.mark_node(second.parent[v], "path");
    path.push_back(second.parent[v]);
  }
  t.set("diameter", second.distance[other]);
  return {second.distance[other], path};
}

void run(const Json& input, Tracer& t) {
  t.legend("pivot", "Start");
  t.legend("target", "Farthest");
  TracedGraph g = t.graph("g", input["graph"]);
  tree_diameter(g, t, static_cast<int>(input["start"].as_int()));
}

ALGOVIZ_TOPIC("graphs/tree-diameter", run)

}  // namespace

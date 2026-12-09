// Brandes' algorithm: how often each node lies on the shortest paths between two others, from one breadth-first search per node.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The rows of the table.
const int DISTANCE = 0;
const int PATHS = 1;
const int DEPENDENCY = 2;

// Breadth-first search from s, then the dependency of s on every node, farthest nodes first.
std::vector<double> single_source(TracedGraph& g, TracedGrid& counts, TracedQueue& queue, TracedStack& order, int s) {
  const int n = g.size();
  std::vector<int> distance(n, -1);
  std::vector<int> paths(n, 0);  // the number of shortest paths from s
  std::vector<double> dependency(n, 0.0);
  std::vector<std::vector<int>> before(n);  // the nodes just before each node on its shortest paths from s
  for (int v = 0; v < n; ++v) {
    counts.clear(DISTANCE, v);
    counts.set(PATHS, v, 0);
    counts.set_real(DEPENDENCY, v, 0.0);
  }

  g.mark_node(s, "pivot");
  distance[s] = 0;
  paths[s] = 1;
  counts.set(DISTANCE, s, 0);
  counts.set(PATHS, s, 1);
  queue.push(s);
  while (!queue.empty()) {
    int v = queue.pop();
    order.push(v);
    if (v != s) {
      g.mark_node(v, "visited");
    }
    for (int w : g.neighbors(v)) {
      if (distance[w] < 0) {
        distance[w] = distance[v] + 1;
        counts.set(DISTANCE, w, distance[w]);
        g.mark_node(w, "frontier");
        queue.push(w);
      }
      if (distance[w] == distance[v] + 1) {
        paths[w] += paths[v];  // every shortest path to v, extended by the edge to w
        counts.set(PATHS, w, paths[w]);
        before[w].push_back(v);
        g.mark_edge(v, w, "tree");
      }
    }
  }

  // Farthest first: when w leaves the stack, everything after it on a shortest path has been counted.
  while (!order.empty()) {
    int w = order.pop();
    counts.set_real(DEPENDENCY, w, dependency[w]);
    for (int v : before[w]) {
      dependency[v] += static_cast<double>(paths[v]) / paths[w] * (1.0 + dependency[w]);
    }
    if (w != s) {
      g.mark_node(w, "done");
    }
  }

  for (int v = 0; v < n; ++v) {
    g.mark_node(v, "idle");
    for (int w : before[v]) {
      g.mark_edge(w, v, "idle");
    }
  }
  return dependency;
}

// Return the betweenness centrality of every node of an unweighted, undirected graph.
//
// The search from each source is shown step by step for the first `shown` sources; for the others only the totals are.
std::vector<double> betweenness(TracedGraph& g, TracedGrid& counts, Tracer& t, int shown) {
  const int n = g.size();
  std::vector<double> centrality(n, 0.0);
  for (int v = 0; v < n; ++v) {
    g.set_value(v, 0);
  }
  TracedQueue queue = t.queue("queue", "g");
  TracedStack order = t.stack("order", "g");
  for (int s = 0; s < n; ++s) {
    if (s == shown) {
      t.note("The other sources work the same way. From here on only the totals are shown");
      for (int v = 0; v < n; ++v) {
        for (int row : {DISTANCE, PATHS, DEPENDENCY}) {
          counts.clear(row, v);
        }
      }
    }
    t.set("source", g.label(s));
    if (s >= shown) {
      t.pause();
    }
    std::vector<double> dependency = single_source(g, counts, queue, order, s);
    if (s >= shown) {
      t.resume();
    }
    for (int v = 0; v < n; ++v) {
      if (v != s && dependency[v] > 0) {
        centrality[v] += dependency[v];
        g.set_value(v, centrality[v]);
      }
    }
  }
  // Each pair u, v was counted twice: once from u and once from v.
  for (int v = 0; v < n; ++v) {
    centrality[v] /= 2;
    g.set_value(v, centrality[v]);
  }
  t.note("Every pair was counted from both ends, so each total is halved");
  double highest = 0.0;
  for (int v = 0; v < n; ++v) {
    highest = std::max(highest, centrality[v]);
  }
  for (int v = 0; v < n; ++v) {
    if (highest > 0 && centrality[v] == highest) {
      g.mark_node(v, "target");
    }
  }
  return centrality;
}

void run(const Json& input, Tracer& t) {
  t.legend("pivot", "Source");
  t.legend("target", "Most central");
  TracedGraph g = t.graph("g", input["graph"]);
  std::vector<std::string> labels;
  for (int v = 0; v < g.size(); ++v) {
    labels.push_back(g.label(v));
  }
  TracedGrid counts = t.table("counts", {"distance", "paths", "dependency"}, labels);
  betweenness(g, counts, t, static_cast<int>(input["shown"].as_int()));
}

ALGOVIZ_TOPIC("graphs/betweenness-centrality", run)

}  // namespace

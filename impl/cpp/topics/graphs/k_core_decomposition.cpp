// k-core decomposition: peel away every node with fewer than k neighbours left, for k = 1, 2, 3, ...; what survives is the k-core.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return the core number of every node: the largest k for which it belongs to the k-core.
//
// The k-core is what is left of an undirected graph after nodes with fewer than k neighbours
// are removed, again and again, until none is left.
std::vector<int> core_numbers(TracedGraph& g, TracedGrid& cores, Tracer& t) {
  const int n = g.size();
  std::vector<int> degree(n, 0);
  for (const Edge& e : g.edges()) {
    degree[e.u] += 1;
    degree[e.v] += 1;
  }
  for (int u = 0; u < n; ++u) {
    g.set_value(u, degree[u]);
  }
  std::vector<bool> removed(n, false);
  std::vector<int> core(n, 0);
  TracedQueue peel = t.queue("peel", "g");
  int remaining = n;
  int k = 0;
  while (remaining > 0) {
    k += 1;
    t.set("k", k);
    std::vector<bool> queued(n, false);
    for (int u = 0; u < n; ++u) {
      if (!removed[u] && degree[u] < k) {
        queued[u] = true;
        g.mark_node(u, "frontier");
        peel.push(u);
      }
    }
    while (!peel.empty()) {
      int u = peel.pop();
      removed[u] = true;
      remaining -= 1;
      core[u] = k - 1;  // u survived into the (k-1)-core but not into the k-core
      cores.set(0, u, core[u]);
      g.clear_value(u);
      g.mark_node(u, "visited");
      for (int v : g.neighbors(u)) {
        if (!removed[v]) {
          g.mark_edge(u, v, "rejected");
          degree[v] -= 1;
          g.set_value(v, degree[v]);
          if (degree[v] < k && !queued[v]) {
            queued[v] = true;
            g.mark_node(v, "frontier");
            peel.push(v);
          }
        }
      }
    }
  }

  int innermost = 0;
  for (int u = 0; u < n; ++u) {
    innermost = std::max(innermost, core[u]);
  }
  t.note("The innermost core is the " + std::to_string(innermost) + "-core: every node in it has at least " +
         std::to_string(innermost) + " neighbours in it");
  for (int u = 0; u < n; ++u) {
    if (core[u] == innermost) {
      g.mark_node(u, "target");
    }
  }
  for (const Edge& e : g.edges()) {
    if (core[e.u] == innermost && core[e.v] == innermost) {
      g.mark_edge(e.u, e.v, "target");
    }
  }
  return core;
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "To peel");
  t.legend("visited", "Peeled");
  t.legend("rejected", "Removed");
  t.legend("target", "Innermost core");
  TracedGraph g = t.graph("g", input["graph"]);
  std::vector<std::string> labels;
  for (int u = 0; u < g.size(); ++u) {
    labels.push_back(g.label(u));
  }
  TracedGrid cores = t.table("cores", {"core"}, labels);
  core_numbers(g, cores, t);
}

ALGOVIZ_TOPIC("graphs/k-core-decomposition", run)

}  // namespace

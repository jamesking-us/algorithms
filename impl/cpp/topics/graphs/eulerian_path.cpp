// Eulerian path: Hierholzer's algorithm walks until it is stuck, then backs up to pick up the edges it missed.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return the nodes of a walk that uses every edge exactly once, or nothing if there is no such walk.
std::vector<int> eulerian_trail(TracedGraph& g, Tracer& t) {
  int n = g.size();
  std::vector<std::pair<int, int>> ends;
  std::vector<std::vector<int>> touching(n);  // the edges at each node
  for (const Edge& edge : g.edges()) {
    touching[edge.u].push_back(static_cast<int>(ends.size()));
    touching[edge.v].push_back(static_cast<int>(ends.size()));
    ends.emplace_back(edge.u, edge.v);
  }

  // A walk enters and leaves a node in pairs of edges, so only its two ends may have an odd number.
  std::vector<int> unused(n);  // edges at each node that the walk has not used yet
  std::vector<int> odd;
  for (int u = 0; u < n; u++) {
    unused[u] = static_cast<int>(touching[u].size());
    g.set_value(u, unused[u]);
    if (unused[u] % 2 == 1) {
      odd.push_back(u);
    }
  }
  for (int u : odd) {
    g.mark_node(u, "target");
  }
  t.set("odd nodes", static_cast<int>(odd.size()));
  if (odd.size() > 2) {
    t.note(std::to_string(odd.size()) +
           " nodes have an odd number of edges. A walk uses up the edges of every node it passes through two at "
           "a time, so only its two ends can be odd: no walk uses every edge once");
    return {};
  }
  int start = 0;
  if (odd.size() == 2) {
    t.note("Two nodes are odd, so the walk must start at one and end at the other. Start at " + g.label(odd[0]));
    start = odd[0];
  } else {
    t.note("No node is odd, so the walk can start anywhere and will end where it started");
    while (start < n - 1 && unused[start] == 0) {
      start++;
    }
  }

  std::vector<bool> used(ends.size(), false);
  std::vector<std::size_t> looked(n, 0);  // how many of each node's edges the walk has already looked at
  TracedStack stack = t.stack("stack", "g");
  TracedList trail = t.list("trail", "g");
  stack.push(start);
  g.mark_node(start, "active");
  while (!stack.empty()) {
    int u = stack.top();
    while (looked[u] < touching[u].size() && used[touching[u][looked[u]]]) {
      looked[u]++;
    }
    if (looked[u] < touching[u].size()) {
      // Walk on along an unused edge.
      int k = touching[u][looked[u]];
      int v = ends[k].first == u ? ends[k].second : ends[k].first;
      used[k] = true;
      g.mark_edge(u, v, "tree");
      unused[u]--;
      g.set_value(u, unused[u]);
      unused[v]--;
      g.set_value(v, unused[v]);
      g.mark_node(u, "frontier");
      stack.push(v);
      g.mark_node(v, "active");
    } else {
      // Stuck: every edge here is used, so this node's place in the trail is settled.
      stack.pop();
      g.mark_node(u, "done");
      if (!trail.empty()) {
        g.mark_edge(trail.get(trail.size() - 1), u, "path");
      }
      trail.append(u);
    }
  }

  if (trail.size() != static_cast<int>(ends.size()) + 1) {
    t.note("The walk is over but some edges were never reached: the graph is in separate pieces, so no walk "
           "uses them all");
    return {};
  }
  return trail.to_vector();
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  eulerian_trail(g, t);
}

ALGOVIZ_TOPIC("graphs/eulerian-path", run)

}  // namespace

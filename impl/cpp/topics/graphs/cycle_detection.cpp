// Cycle detection in a directed graph: depth-first search that watches its own path.
#include <algorithm>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum class State { Unseen, OnPath, Finished };

// The cycle is the path from v down to u, followed by the edge u -> v.
void record_cycle(TracedGraph& g, int u, int v, const std::vector<int>& parent, TracedList& cycle) {
  std::vector<int> nodes{u};
  while (nodes.back() != v) {
    nodes.push_back(parent[nodes.back()]);
  }
  std::reverse(nodes.begin(), nodes.end());
  for (std::size_t k = 0; k < nodes.size(); ++k) {
    cycle.append(nodes[k]);
    g.mark_node(nodes[k], "path");
    g.mark_edge(nodes[k], nodes[(k + 1) % nodes.size()], "path");
  }
}

// Explore everything reachable from u. Return true as soon as a cycle has been found.
bool visit(TracedGraph& g, Tracer& t, int u, std::vector<State>& state, std::vector<int>& parent,
           TracedList& cycle) {
  t.enter("visit", {{"node", g.label(u)}});
  state[u] = State::OnPath;
  g.mark_node(u, "active");
  bool found = false;
  for (int v : g.neighbors(u)) {
    if (state[v] == State::OnPath) {
      record_cycle(g, u, v, parent, cycle);  // v leads to u, and u -> v closes the loop
      found = true;
    } else if (state[v] == State::Unseen) {
      parent[v] = u;
      g.mark_edge(u, v, "tree");
      found = visit(g, t, v, state, parent, cycle);
    } else {
      g.mark_edge(u, v, "rejected");  // v is finished: nothing beyond it leads back here
    }
    if (found) {
      break;
    }
  }
  if (!found) {
    state[u] = State::Finished;
    g.mark_node(u, "visited");
  }
  t.exit();
  return found;
}

// Return the nodes of one cycle, in the order the edges run, or an empty list if there is none.
std::vector<int> find_cycle(TracedGraph& g, Tracer& t) {
  std::vector<State> state(g.size(), State::Unseen);
  std::vector<int> parent(g.size(), -1);
  TracedList cycle = t.list("cycle", "g");

  for (int start = 0; start < g.size(); ++start) {
    if (state[start] == State::Unseen && visit(g, t, start, state, parent, cycle)) {
      break;
    }
  }
  if (cycle.empty()) {
    t.note("Every node finished without an edge back to the current path: no cycle");
  }
  return cycle.to_vector();
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  find_cycle(g, t);
}

ALGOVIZ_TOPIC("graphs/cycle-detection", run)

}  // namespace

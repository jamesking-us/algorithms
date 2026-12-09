// Deadlock detection: when every resource has a single instance, the processes are deadlocked
// exactly when the wait-for graph has a cycle. Build that graph from the resource-allocation graph,
// then search it depth first for a cycle.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum class State { Unseen, OnPath, Finished };

// In the resource-allocation graph an edge P -> R is a request and R -> Q an assignment.
// P waits for Q when it requests a resource that Q holds. Return the wait-for edges and, for
// each, the resource it goes through.
std::pair<std::vector<std::pair<int, int>>, std::vector<int>> wait_for_edges(TracedGraph& rag, int processes) {
  std::vector<std::pair<int, int>> edges;
  std::vector<int> via;
  for (int p = 0; p < processes; p++) {
    for (int r : rag.neighbors(p)) {    // p requests r
      for (int q : rag.neighbors(r)) {  // r is held by q
        if (std::find(edges.begin(), edges.end(), std::make_pair(p, q)) == edges.end()) {
          edges.emplace_back(p, q);
          via.push_back(r);
        }
      }
    }
  }
  return {edges, via};
}

// The cycle is the path from v down to u, followed by the edge u -> v.
void record_cycle(TracedGraph& g, int u, int v, const std::vector<int>& parent, TracedList& cycle) {
  std::vector<int> nodes{u};
  while (nodes.back() != v) nodes.push_back(parent[static_cast<std::size_t>(nodes.back())]);
  std::reverse(nodes.begin(), nodes.end());
  for (std::size_t k = 0; k < nodes.size(); ++k) {
    cycle.append(nodes[k]);
    g.mark_node(nodes[k], "path");
    g.mark_edge(nodes[k], nodes[(k + 1) % nodes.size()], "path");
  }
}

// Follow everything u waits for. Return true as soon as a cycle has been found.
bool visit(TracedGraph& g, Tracer& t, int u, std::vector<State>& state, std::vector<int>& parent, TracedList& cycle) {
  t.enter("visit", {{"process", g.label(u)}});
  state[static_cast<std::size_t>(u)] = State::OnPath;
  g.mark_node(u, "active");
  bool found = false;
  for (int v : g.neighbors(u)) {
    if (state[static_cast<std::size_t>(v)] == State::OnPath) {
      record_cycle(g, u, v, parent, cycle);  // v waits, through the path, for u, and u waits for v
      found = true;
    } else if (state[static_cast<std::size_t>(v)] == State::Unseen) {
      parent[static_cast<std::size_t>(v)] = u;
      g.mark_edge(u, v, "tree");
      found = visit(g, t, v, state, parent, cycle);
    } else {
      g.mark_edge(u, v, "rejected");  // v is finished: nothing it waits for leads back here
    }
    if (found) break;
  }
  if (!found) {
    state[static_cast<std::size_t>(u)] = State::Finished;
    g.mark_node(u, "visited");
  }
  t.exit();
  return found;
}

// Return the processes on one cycle of the wait-for graph, in the order they wait for one
// another, or an empty list if there is no cycle.
std::vector<int> find_deadlock(TracedGraph& g, Tracer& t) {
  std::vector<State> state(static_cast<std::size_t>(g.size()), State::Unseen);
  std::vector<int> parent(static_cast<std::size_t>(g.size()), -1);
  TracedList cycle = t.list("deadlocked", "wait-for");
  for (int start = 0; start < g.size(); ++start) {
    if (state[static_cast<std::size_t>(start)] == State::Unseen && visit(g, t, start, state, parent, cycle)) break;
  }
  return cycle.to_vector();
}

// Detect a deadlock among the first `processes` nodes of the resource-allocation graph.
std::vector<int> detect(const Json& graph, int processes, Tracer& t) {
  TracedGraph rag = t.graph("resources", graph);
  auto [edges, via] = wait_for_edges(rag, processes);
  const Json::Array& all = graph["nodes"].as_array();
  Json::Array nodes(all.begin(), all.begin() + processes);
  Json::Array edge_list;
  for (const auto& [p, q] : edges) edge_list.push_back(Json(Json::Array{p, q}));
  TracedGraph wait_for = t.graph(
      "wait-for", Json(Json::Object{{"directed", true}, {"nodes", Json(nodes)}, {"edges", Json(edge_list)}}));
  std::vector<int> cycle = find_deadlock(wait_for, t);
  if (cycle.empty()) {
    t.note("Every process finished without waiting, through others, for itself: no deadlock");
    return cycle;
  }
  std::string names;
  for (std::size_t k = 0; k < cycle.size(); k++) names += (k == 0 ? "" : ", ") + wait_for.label(cycle[k]);
  t.note(names + " wait for one another in a circle: they are deadlocked");
  for (std::size_t k = 0; k < cycle.size(); k++) {
    int p = cycle[k];
    int q = cycle[(k + 1) % cycle.size()];
    auto edge = std::find(edges.begin(), edges.end(), std::make_pair(p, q));
    int r = via[static_cast<std::size_t>(edge - edges.begin())];
    rag.mark_node(p, "path");
    rag.mark_node(r, "path");
    rag.mark_edge(p, r, "path");
    rag.mark_edge(r, q, "path");
  }
  return cycle;
}

void run(const Json& input, Tracer& t) {
  t.legend("path", "Deadlocked");
  detect(input["graph"], static_cast<int>(input["processes"].as_int()), t);
}

ALGOVIZ_TOPIC("systems/deadlock-detection", run)

}  // namespace

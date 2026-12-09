// Hamiltonian path by backtracking: extend a path to an unvisited neighbour, and step back from every dead end.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The path built so far, kept on a stack, and which nodes it already visits.
struct Search {
  TracedGraph& g;
  bool cycle;  // whether the path must also close up into a cycle
  TracedStack stack;
  std::vector<int> path;
  std::vector<bool> on_path;

  Search(TracedGraph& graph, Tracer& t, bool close)
      : g(graph), cycle(close), stack(t.stack("path", "g")), on_path(graph.size(), false) {}

  // Add u to the path and try to finish it from there. If that fails, take u off again and return false.
  bool extend(int u) {
    if (!path.empty()) {
      g.mark_edge(path.back(), u, "path");
    }
    path.push_back(u);
    on_path[u] = true;
    stack.push(u);
    g.mark_node(u, path.size() == 1 ? "pivot" : "path");

    if (static_cast<int>(path.size()) == g.size()) {
      if (!cycle) {
        return true;
      }
      for (int v : g.neighbors(u)) {
        if (v == path[0]) {
          g.mark_edge(u, v, "path");  // the edge back to the start closes the cycle
          return true;
        }
      }
    } else {
      for (int v : g.neighbors(u)) {
        if (!on_path[v] && extend(v)) {
          return true;
        }
      }
    }

    // A dead end: no way on from u reaches every node. Step back.
    stack.pop();
    on_path[u] = false;
    path.pop_back();
    g.mark_node(u, "idle");
    if (!path.empty()) {
      g.mark_edge(path.back(), u, "idle");
    }
    return false;
  }
};

// Return the nodes of a path that visits every node once (closing into a cycle if `cycle`), or nothing if there is none.
std::vector<int> hamiltonian_path(TracedGraph& g, Tracer& t, bool cycle) {
  Search search(g, t, cycle);
  // A cycle passes through every node, so it may as well start at the first; a path may start anywhere.
  const int starts = cycle ? 1 : g.size();
  for (int start = 0; start < starts; start++) {
    if (search.extend(start)) {
      for (int u : search.path) {
        g.mark_node(u, "done");
      }
      t.set("length", static_cast<int>(search.path.size()));
      return search.path;
    }
  }
  t.note(std::string("Every start has been tried: there is no Hamiltonian ") + (cycle ? "cycle" : "path"));
  return {};
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  hamiltonian_path(g, t, input["cycle"].as_bool());
}

ALGOVIZ_TOPIC("graphs/hamiltonian-path", run)

}  // namespace

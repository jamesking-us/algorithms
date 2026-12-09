// Bridges and articulation points: one depth-first search finds every edge and node the graph cannot lose.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int kDisc = 0;  // the two rows of the table
constexpr int kLow = 1;

std::vector<std::string> labels_of(const TracedGraph& g) {
  std::vector<std::string> labels;
  for (int u = 0; u < g.size(); u++) {
    labels.push_back(g.label(u));
  }
  return labels;
}

// A depth-first search that numbers nodes as it discovers them and tracks how high each subtree can climb.
struct Search {
  TracedGraph& g;
  Tracer& t;
  TracedGrid times;
  std::vector<int> disc;  // when each node was discovered, counting from 1; 0: not yet
  std::vector<int> low;   // the earliest node its subtree reaches with at most one edge that leaves the tree
  int clock = 0;
  std::vector<std::pair<int, int>> bridges;
  std::vector<bool> is_cut;

  Search(TracedGraph& graph, Tracer& tracer)
      : g(graph),
        t(tracer),
        times(tracer.table("times", {"disc", "low"}, labels_of(graph))),
        disc(graph.size(), 0),
        low(graph.size(), 0),
        is_cut(graph.size(), false) {}

  void set_low(int u, int time) {
    low[u] = time;
    times.set(kLow, u, time);
    g.set_value(u, time);
  }

  // Explore everything reachable from u that is not discovered yet. `parent` is -1 at a root.
  void visit(int u, int parent) {
    t.enter("visit", {{"node", g.label(u)}});
    clock++;
    disc[u] = clock;
    times.set(kDisc, u, clock);
    set_low(u, clock);
    g.mark_node(u, "active");
    int children = 0;
    for (int v : g.neighbors(u)) {
      if (v == parent) {
        continue;  // the edge we came down
      }
      if (disc[v] == 0) {
        children++;
        if (parent == -1 && children == 2) {
          found_root_cut(u);
        }
        g.mark_edge(u, v, "tree");
        visit(v, u);
        if (low[v] < low[u]) {
          set_low(u, low[v]);  // whatever v's subtree reaches, u's subtree reaches too
        }
        if (low[v] > disc[u]) {
          found_bridge(u, v);
        }
        if (parent != -1 && low[v] >= disc[u] && !is_cut[u]) {
          found_cut(u, v);
        }
      } else if (disc[v] < disc[u]) {
        g.mark_edge(u, v, "rejected");  // an edge back up to an ancestor: it closes a cycle
        if (disc[v] < low[u]) {
          set_low(u, disc[v]);
        }
      }
    }
    if (!is_cut[u]) {
      g.mark_node(u, "visited");
    }
    t.exit();
  }

  void found_bridge(int u, int v) {
    t.note("low[" + g.label(v) + "] = " + std::to_string(low[v]) + " > disc[" + g.label(u) +
           "] = " + std::to_string(disc[u]) + ": nothing under " + g.label(v) + " reaches " + g.label(u) +
           " or higher, so " + g.label(u) + " – " + g.label(v) + " is a bridge");
    bridges.emplace_back(u, v);
    g.mark_edge(u, v, "target");
    t.set("bridges", static_cast<int>(bridges.size()));
  }

  void found_cut(int u, int v) {
    t.note("low[" + g.label(v) + "] = " + std::to_string(low[v]) + " ≥ disc[" + g.label(u) +
           "] = " + std::to_string(disc[u]) + ": everything under " + g.label(v) + " hangs on " + g.label(u) +
           ", so " + g.label(u) + " is a cut vertex");
    mark_cut(u);
  }

  void found_root_cut(int u) {
    t.note(g.label(u) + " is where the search began and it has a second subtree: only " + g.label(u) +
           " joins the two, so it is a cut vertex");
    mark_cut(u);
  }

  void mark_cut(int u) {
    is_cut[u] = true;
    g.mark_node(u, "target");
    t.set("cut vertices", static_cast<int>(std::count(is_cut.begin(), is_cut.end(), true)));
  }
};

struct Result {
  std::vector<std::pair<int, int>> bridges;  // (parent, child), in the order they are proved
  std::vector<int> cut_vertices;
};

// Return the bridges and the cut vertices of an undirected graph.
Result bridges_and_articulation_points(TracedGraph& g, Tracer& t) {
  Search search(g, t);
  t.set("bridges", 0);
  t.set("cut vertices", 0);
  for (int start = 0; start < g.size(); start++) {
    if (search.disc[start] == 0) {
      search.visit(start, -1);
    }
  }
  Result result{search.bridges, {}};
  for (int u = 0; u < g.size(); u++) {
    if (search.is_cut[u]) {
      result.cut_vertices.push_back(u);
    }
  }
  return result;
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  bridges_and_articulation_points(g, t);
}

ALGOVIZ_TOPIC("graphs/bridges-and-articulation-points", run)

}  // namespace

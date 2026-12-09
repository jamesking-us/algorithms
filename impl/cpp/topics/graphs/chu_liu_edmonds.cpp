// Chu-Liu/Edmonds: the cheapest set of edges that reaches every node from a root, by choosing and contracting cycles.
#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// An edge of a contracted graph: one of the original edges, with its ends as numbered in that graph.
struct LevelEdge {
  int u;
  int v;
  int w;
  int k;  // the original edge
};

// A directed weighted graph, the root, and what the contractions have done to it so far.
// An edge of a contracted graph is still one of the original edges, with its ends renamed:
// a node made by contracting a cycle gets a new number from n upwards.
struct Arborescence {
  TracedGraph& g;
  Tracer& t;
  int root;
  std::vector<int> tail;
  std::vector<int> head;
  std::vector<int> original;
  std::vector<std::string> state;          // how each edge is marked
  std::vector<std::vector<int>> members;  // the original nodes inside each node, contracted ones included
  std::vector<int> taken;                  // how much has been taken off every edge into each original node
  int contractions = 0;

  Arborescence(TracedGraph& graph, Tracer& tracer, int root_node)
      : g(graph), t(tracer), root(root_node), taken(graph.size(), 0) {
    for (const Edge& edge : g.edges()) {
      tail.push_back(edge.u);
      head.push_back(edge.v);
      original.push_back(static_cast<int>(edge.weight));
    }
    state.assign(original.size(), "idle");
    for (int u = 0; u < g.size(); u++) {
      members.push_back({u});
    }
  }

  void paint(int k, const std::string& to) {
    if (state[k] != to) {
      state[k] = to;
      g.mark_edge(tail[k], head[k], to);
    }
  }

  std::string names(std::vector<int> group) const {
    std::sort(group.begin(), group.end());
    std::string text = g.label(group[0]);
    for (std::size_t i = 1; i < group.size(); i++) {
      text += (i + 1 == group.size() ? " and " : ", ") + g.label(group[i]);
    }
    return text;
  }

  // The original edges of a cheapest arborescence of this graph, or nothing if some node cannot be reached.
  std::optional<std::vector<int>> solve(const std::vector<int>& nodes, const std::vector<LevelEdge>& edges, int depth) {
    t.enter("solve", {{"depth", depth}, {"nodes", static_cast<int>(nodes.size())}});
    // Every node but the root takes its cheapest incoming edge (the first, if several tie).
    std::vector<int> cheapest(members.size(), -1);  // an index into `edges`
    for (int i = 0; i < static_cast<int>(edges.size()); i++) {
      const LevelEdge& e = edges[i];
      if (e.v != root) {
        g.inspect(tail[e.k], head[e.k]);
        if (cheapest[e.v] == -1 || e.w < edges[cheapest[e.v]].w) {
          cheapest[e.v] = i;
        }
      }
    }
    for (int v : nodes) {
      if (v == root) {
        continue;
      }
      if (cheapest[v] == -1) {
        t.note("No edge leads into " + names(members[v]) + " from anywhere else, so the root cannot reach it");
        for (int x : members[v]) {
          g.mark_node(x, "rejected");
        }
        t.exit();
        return std::nullopt;
      }
      paint(edges[cheapest[v]].k, "frontier");
    }

    std::vector<int> parent(members.size(), -1);
    for (int v : nodes) {
      if (v != root) {
        parent[v] = edges[cheapest[v]].u;
      }
    }
    std::vector<int> cycle = find_cycle(nodes, parent);
    if (cycle.empty()) {
      t.exit();
      std::vector<int> chosen;
      for (int v : nodes) {
        if (v != root) {
          chosen.push_back(edges[cheapest[v]].k);
        }
      }
      return chosen;
    }

    // Contract the cycle into one new node. An edge entering the cycle at v now costs what it
    // would add to the cycle: its weight less the weight of v's own choice, which it replaces.
    std::vector<bool> inside(members.size() + 1, false);
    std::vector<int> group;
    for (int v : cycle) {
      inside[v] = true;
      group.insert(group.end(), members[v].begin(), members[v].end());
    }
    t.note("The cheapest edges into " + names(group) + " form a cycle: contract it into one node");
    for (int v : cycle) {
      paint(edges[cheapest[v]].k, "active");
    }
    const int merged = static_cast<int>(members.size());
    members.push_back(group);
    contractions++;
    std::vector<LevelEdge> contracted;
    for (const LevelEdge& e : edges) {
      if (inside[e.u] && inside[e.v]) {
        if (state[e.k] != "active") {
          paint(e.k, "rejected");  // inside the cycle: it can never be needed
        }
      } else if (inside[e.v]) {
        int reduced = e.w - edges[cheapest[e.v]].w;
        if (reduced != e.w) {
          g.set_weight(tail[e.k], head[e.k], reduced);
        }
        contracted.push_back({e.u, merged, reduced, e.k});
      } else if (inside[e.u]) {
        contracted.push_back({merged, e.v, e.w, e.k});
      } else {
        contracted.push_back(e);
      }
    }
    for (int v : cycle) {
      for (int x : members[v]) {
        taken[x] += edges[cheapest[v]].w;
        g.set_value(x, taken[x]);
      }
    }
    std::vector<int> rest;
    for (int v : nodes) {
      if (!inside[v]) {
        rest.push_back(v);
      }
    }
    rest.push_back(merged);

    std::optional<std::vector<int>> chosen = solve(rest, contracted, depth + 1);
    if (!chosen) {
      t.exit();
      return std::nullopt;
    }
    // Expand: exactly one chosen edge enters the cycle. At the node where it enters, it
    // replaces that node's own choice; every other edge of the cycle stays.
    std::vector<int> head_here(original.size(), -1);
    for (const LevelEdge& e : edges) {
      head_here[e.k] = e.v;
    }
    int entry = *std::find_if(chosen->begin(), chosen->end(), [&](int k) { return inside[head_here[k]]; });
    int dropped = edges[cheapest[head_here[entry]]].k;
    t.note("Expand " + names(group) + ": " + g.label(tail[entry]) + " → " + g.label(head[entry]) + " enters it, so " +
           g.label(tail[dropped]) + " → " + g.label(head[dropped]) + " leaves the cycle");
    paint(dropped, "rejected");
    t.exit();
    for (int v : cycle) {
      if (edges[cheapest[v]].k != dropped) {
        chosen->push_back(edges[cheapest[v]].k);
      }
    }
    return chosen;
  }

  // Follow each node's chosen edge backwards. Return the nodes of the first cycle met, in edge order, or nothing.
  std::vector<int> find_cycle(const std::vector<int>& nodes, const std::vector<int>& parent) const {
    std::vector<int> walk(members.size(), -1);  // which walk first reached each node
    for (int number = 0; number < static_cast<int>(nodes.size()); number++) {
      int v = nodes[number];
      while (v != root && walk[v] == -1) {
        walk[v] = number;
        v = parent[v];
      }
      if (v != root && walk[v] == number) {
        std::vector<int> cycle{v};
        for (int u = parent[v]; u != v; u = parent[u]) {
          cycle.push_back(u);
        }
        std::reverse(cycle.begin(), cycle.end());
        return cycle;
      }
    }
    return {};
  }
};

struct Result {
  std::optional<std::vector<int>> chosen;  // the edges of a cheapest arborescence, in input order, if there is one
  int contractions;                        // how many cycles were contracted
};

Result min_arborescence(TracedGraph& g, Tracer& t, int root) {
  Arborescence a(g, t, root);
  g.mark_node(root, "pivot");
  std::vector<LevelEdge> edges;
  for (int k = 0; k < static_cast<int>(a.original.size()); k++) {
    edges.push_back({a.tail[k], a.head[k], a.original[k], k});
  }
  std::vector<int> nodes;
  for (int u = 0; u < g.size(); u++) {
    nodes.push_back(u);
  }
  std::optional<std::vector<int>> chosen = a.solve(nodes, edges, 0);
  if (!chosen) {
    return {std::nullopt, a.contractions};
  }

  // Show the answer on the original weights.
  for (int u = 0; u < g.size(); u++) {
    if (a.taken[u] > 0) {
      g.clear_value(u);
    }
  }
  for (int k = 0; k < static_cast<int>(a.original.size()); k++) {
    if (static_cast<int>(g.weight(a.tail[k], a.head[k])) != a.original[k]) {
      g.set_weight(a.tail[k], a.head[k], a.original[k]);
    }
  }
  std::vector<bool> in_answer(a.original.size(), false);
  int total = 0;
  for (int k : *chosen) {
    in_answer[k] = true;
    total += a.original[k];
  }
  for (int k = 0; k < static_cast<int>(a.original.size()); k++) {
    if (in_answer[k]) {
      a.paint(k, "tree");
    } else if (a.state[k] != "rejected") {
      a.paint(k, "idle");
    }
  }
  t.set("total weight", total);
  std::sort(chosen->begin(), chosen->end());
  return {chosen, a.contractions};
}

void run(const Json& input, Tracer& t) {
  TracedGraph g = t.graph("g", input["graph"]);
  min_arborescence(g, t, static_cast<int>(input["root"].as_int()));
}

ALGOVIZ_TOPIC("graphs/chu-liu-edmonds", run)

}  // namespace

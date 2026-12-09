// 2-SAT: decide whether clauses of two literals can all hold at once, from the strongly connected components of the implication graph.
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Literal +i (variable i is true) is node 2(i - 1); literal -i (it is false) is the node after it.
int node(int literal) { return 2 * (std::abs(literal) - 1) + (literal < 0 ? 1 : 0); }

// The edges of the implication graph: a clause (a or b) means "not a implies b" and "not b implies a".
Json implications(const Json& clauses) {
  Json::Array edges;
  for (const Json& clause : clauses.as_array()) {
    int a = static_cast<int>(clause[0].as_int());
    int b = static_cast<int>(clause[1].as_int());
    edges.push_back(Json(Json::Array{node(-a), node(b)}));
    if (a != b) {
      edges.push_back(Json(Json::Array{node(-b), node(a)}));
    }
  }
  return Json(edges);
}

// First pass: depth-first search that stacks each node at the moment it finishes.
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
    }
  }
  t.exit();
}

// Kosaraju's algorithm. Returns each node's component, numbered from 1 in topological order.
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

// Return a value for each variable that makes every clause true, or nothing if there is none.
// Node 2i of g is variable i, node 2i + 1 its negation, and every edge is an implication.
std::optional<std::vector<bool>> satisfy(TracedGraph& g, Tracer& t) {
  std::vector<int> component = strongly_connected_components(g, t);
  std::vector<bool> values;
  for (int i = 0; i < g.size() / 2; ++i) {
    int x = 2 * i;
    int not_x = 2 * i + 1;
    if (component[x] == component[not_x]) {
      g.mark_node(x, "rejected");
      g.mark_node(not_x, "rejected");
      t.note(g.label(x) + " and " + g.label(not_x) + " are in one component, so each implies the other: no values work");
      return std::nullopt;
    }
    // Components are numbered in topological order. Make true the literal whose component comes later:
    // nothing it leads to can lead back to its negation.
    bool value = component[x] > component[not_x];
    g.mark_node(value ? x : not_x, "path");
    g.mark_node(value ? not_x : x, "rejected");
    t.set(g.label(x), value ? "true" : "false");
    values.push_back(value);
  }
  return values;
}

// The clauses written out, such as "(x1 ∨ ¬x2) ∧ (x2 ∨ x3)".
std::string formula(const Json& literals, const Json& clauses) {
  std::string text;
  for (const Json& clause : clauses.as_array()) {
    const std::string& a = literals[node(static_cast<int>(clause[0].as_int()))]["label"].as_string();
    const std::string& b = literals[node(static_cast<int>(clause[1].as_int()))]["label"].as_string();
    text += (text.empty() ? "(" : " ∧ (") + a + " ∨ " + b + ")";
  }
  return text;
}

void run(const Json& input, Tracer& t) {
  const Json& literals = input["literals"];
  const Json& clauses = input["clauses"];
  t.set("formula", formula(literals, clauses));
  TracedGraph g = t.graph(
      "g", Json(Json::Object{{"directed", true}, {"nodes", literals}, {"edges", implications(clauses)}}));
  satisfy(g, t);
}

ALGOVIZ_TOPIC("graphs/two-sat", run)

}  // namespace

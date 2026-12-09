// Critical path method: earliest and latest start of every task in a project, and the chain of tasks that cannot slip.
#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The rows of the table.
const int DURATION = 0;
const int EARLY_START = 1;
const int EARLY_FINISH = 2;
const int LATE_START = 3;
const int LATE_FINISH = 4;
const int SLACK = 5;

// Kahn's algorithm, untraced except for the order it produces.
std::vector<int> topological_order(TracedGraph& g, Tracer& t) {
  std::vector<int> indegree(g.size(), 0);
  std::vector<std::vector<int>> successors(g.size());
  for (const Edge& e : g.edges()) {
    indegree[e.v] += 1;
    successors[e.u].push_back(e.v);
  }
  TracedList order = t.list("order", "g");
  std::vector<int> ready;
  for (int u = 0; u < g.size(); ++u) {
    if (indegree[u] == 0) {
      ready.push_back(u);
    }
  }
  for (std::size_t head = 0; head < ready.size(); ++head) {
    int u = ready[head];
    order.append(u);
    for (int v : successors[u]) {
      indegree[v] -= 1;
      if (indegree[v] == 0) {
        ready.push_back(v);
      }
    }
  }
  return order.to_vector();
}

// Return the length of the project and the slack of every task.
//
// Node u is a task that takes duration[u]; an edge u -> v says that v cannot start before u finishes.
// The graph must have no cycle.
std::pair<int, std::vector<int>> critical_path(TracedGraph& g, TracedGrid& schedule, Tracer& t,
                                               const std::vector<int>& duration) {
  const int n = g.size();
  for (int u = 0; u < n; ++u) {
    schedule.set(DURATION, u, duration[u]);
    g.set_value(u, 0);
  }
  std::vector<int> order = topological_order(g, t);

  // Forward pass: a task can start once the last of the tasks before it has finished.
  std::vector<int> early_start(n, 0);
  std::vector<int> early_finish(n, 0);
  for (int u : order) {
    g.mark_node(u, "active");
    schedule.set(EARLY_START, u, early_start[u]);
    early_finish[u] = early_start[u] + duration[u];
    schedule.set(EARLY_FINISH, u, early_finish[u]);
    for (int v : g.neighbors(u)) {
      if (early_finish[u] > early_start[v]) {
        early_start[v] = early_finish[u];
        g.set_value(v, early_start[v]);
      }
    }
    g.mark_node(u, "visited");
  }
  int length = 0;
  for (int u = 0; u < n; ++u) {
    length = std::max(length, early_finish[u]);
  }
  t.set("project length", length);

  // Backward pass: a task must finish before the first of the tasks after it has to start.
  t.note("Backward pass, from the end: the latest each task may finish without delaying the project");
  for (int u = 0; u < n; ++u) {
    g.clear_value(u);
  }
  std::vector<int> late_start(n, 0);
  std::vector<int> late_finish(n, length);
  std::vector<int> slack(n, 0);
  for (auto it = order.rbegin(); it != order.rend(); ++it) {
    int u = *it;
    g.mark_node(u, "active");
    for (int v : g.neighbors(u)) {
      if (late_start[v] < late_finish[u]) {
        late_finish[u] = late_start[v];
      }
    }
    schedule.set(LATE_FINISH, u, late_finish[u]);
    late_start[u] = late_finish[u] - duration[u];
    schedule.set(LATE_START, u, late_start[u]);
    slack[u] = late_start[u] - early_start[u];
    schedule.set(SLACK, u, slack[u]);
    g.set_value(u, slack[u]);
    g.mark_node(u, slack[u] == 0 ? "path" : "done");
  }

  // A dependency is critical when it joins two critical tasks with no gap between them.
  for (const Edge& e : g.edges()) {
    if (slack[e.u] == 0 && slack[e.v] == 0 && early_finish[e.u] == early_start[e.v]) {
      g.mark_edge(e.u, e.v, "path");
    }
  }
  return {length, slack};
}

void run(const Json& input, Tracer& t) {
  t.legend("path", "Critical");
  t.legend("done", "Has slack");
  TracedGraph g = t.graph("g", input["graph"]);
  std::vector<std::string> labels;
  for (int u = 0; u < g.size(); ++u) {
    labels.push_back(g.label(u));
  }
  TracedGrid schedule = t.table(
      "schedule", {"duration", "earliest start", "earliest finish", "latest start", "latest finish", "slack"}, labels);
  critical_path(g, schedule, t, input["durations"].as_int_vector());
}

ALGOVIZ_TOPIC("graphs/critical-path-method", run)

}  // namespace

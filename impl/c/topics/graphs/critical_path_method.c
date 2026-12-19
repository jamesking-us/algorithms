// Critical path method: earliest and latest start of every task in a project, and the chain of tasks that cannot slip.
#include "algoviz/topic.h"

// The rows of the table.
enum { DURATION = 0, EARLY_START = 1, EARLY_FINISH = 2, LATE_START = 3, LATE_FINISH = 4, SLACK = 5 };

// Kahn's algorithm, untraced except for the order it produces.
static const int *topological_order(AvGraph *g, AvTracer *t, int *count) {
  int *indegree = AV_NEW(int, av_graph_size(g));
  AvInts *successors = AV_NEW(AvInts, av_graph_size(g));
  for (int k = 0; k < av_graph_edge_count(g); k++) {
    AvEdge e = av_graph_edge(g, k);
    indegree[e.v] += 1;
    av_push(&successors[e.u], e.v);
  }
  AvList *order = av_list(t, "order", "g");
  AvInts ready = {0};
  for (int u = 0; u < av_graph_size(g); ++u) {
    if (indegree[u] == 0) {
      av_push(&ready, u);
    }
  }
  for (int head = 0; head < ready.len; ++head) {
    int u = ready.items[head];
    av_list_append(order, u);
    for (int i = 0; i < successors[u].len; i++) {
      int v = successors[u].items[i];
      indegree[v] -= 1;
      if (indegree[v] == 0) {
        av_push(&ready, v);
      }
    }
  }
  *count = av_list_size(order);
  return av_list_values(order);
}

// Return the length of the project and fill in the slack of every task.
//
// Node u is a task that takes duration[u]; an edge u -> v says that v cannot start before u finishes.
// The graph must have no cycle.
static int critical_path(AvGraph *g, AvGrid *schedule, AvTracer *t, const int *duration, int *slack) {
  const int n = av_graph_size(g);
  for (int u = 0; u < n; ++u) {
    av_grid_set(schedule, DURATION, u, duration[u]);
    av_graph_set_value(g, u, 0);
  }
  int count;
  const int *order = topological_order(g, t, &count);

  // Forward pass: a task can start once the last of the tasks before it has finished.
  int *early_start = AV_NEW(int, n);
  int *early_finish = AV_NEW(int, n);
  for (int i = 0; i < count; i++) {
    int u = order[i];
    av_graph_mark_node(g, u, "active");
    av_grid_set(schedule, EARLY_START, u, early_start[u]);
    early_finish[u] = early_start[u] + duration[u];
    av_grid_set(schedule, EARLY_FINISH, u, early_finish[u]);
    for (int k = 0; k < av_graph_degree(g, u); k++) {
      int v = av_graph_neighbor(g, u, k);
      if (early_finish[u] > early_start[v]) {
        early_start[v] = early_finish[u];
        av_graph_set_value(g, v, early_start[v]);
      }
    }
    av_graph_mark_node(g, u, "visited");
  }
  int length = 0;
  for (int u = 0; u < n; ++u) {
    if (early_finish[u] > length) length = early_finish[u];
  }
  av_set(t, "project length", av_int(length));

  // Backward pass: a task must finish before the first of the tasks after it has to start.
  av_note(t, "Backward pass, from the end: the latest each task may finish without delaying the project");
  for (int u = 0; u < n; ++u) {
    av_graph_clear_value(g, u);
  }
  int *late_start = AV_NEW(int, n);
  int *late_finish = AV_NEW(int, n);
  for (int u = 0; u < n; ++u) {
    late_finish[u] = length;
    slack[u] = 0;
  }
  for (int i = count - 1; i >= 0; i--) {
    int u = order[i];
    av_graph_mark_node(g, u, "active");
    for (int k = 0; k < av_graph_degree(g, u); k++) {
      int v = av_graph_neighbor(g, u, k);
      if (late_start[v] < late_finish[u]) {
        late_finish[u] = late_start[v];
      }
    }
    av_grid_set(schedule, LATE_FINISH, u, late_finish[u]);
    late_start[u] = late_finish[u] - duration[u];
    av_grid_set(schedule, LATE_START, u, late_start[u]);
    slack[u] = late_start[u] - early_start[u];
    av_grid_set(schedule, SLACK, u, slack[u]);
    av_graph_set_value(g, u, slack[u]);
    av_graph_mark_node(g, u, slack[u] == 0 ? "path" : "done");
  }

  // A dependency is critical when it joins two critical tasks with no gap between them.
  for (int k = 0; k < av_graph_edge_count(g); k++) {
    AvEdge e = av_graph_edge(g, k);
    if (slack[e.u] == 0 && slack[e.v] == 0 && early_finish[e.u] == early_start[e.v]) {
      av_graph_mark_edge(g, e.u, e.v, "path");
    }
  }
  return length;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "path", "Critical");
  av_legend(t, "done", "Has slack");
  AvGraph *g = av_graph(t, "g", av_get(input, "graph"), NULL);
  const char **labels = AV_NEW(const char *, av_graph_size(g));
  for (int u = 0; u < av_graph_size(g); ++u) {
    labels[u] = av_graph_label(g, u);
  }
  const char *rows[] = {"duration", "earliest start", "earliest finish", "latest start", "latest finish", "slack"};
  AvGrid *schedule = av_table(t, "schedule", rows, 6, labels, av_graph_size(g));
  critical_path(g, schedule, t, av_as_ints(av_get(input, "durations")), AV_NEW(int, av_graph_size(g)));
}

ALGOVIZ_TOPIC("graphs/critical-path-method", run);

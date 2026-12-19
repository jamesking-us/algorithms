// Task graph and shared task list: tasks with durations and dependencies, and a pool of agents that
// claim work from one shared list. A task goes on the list when everything it depends on is done; an
// idle agent takes the task at the head of the list; the clock jumps to the next finish. A task whose
// attempt fails goes back on the list. The agents are stand-ins: a task simply takes its duration.
#include "algoviz/topic.h"

enum { STATE = 0, AGENT = 1, START = 2, END = 3, TRIES = 4 };  // the columns of the board

static const char *const BOARD_COLUMNS[] = {"state", "agent", "start", "end", "tries"};

typedef struct {
  int finish;  // when the last task ends
  int *start;  // for every task, the start of its successful attempt
  int *end;
} Schedule;

// Put a task that nothing blocks any more on the shared list.
static void post(AvGraph *g, AvGrid *board, AvQueue *ready, int u) {
  av_queue_push(ready, u);
  av_graph_mark_node(g, u, "frontier");
  av_grid_set_text(board, u, STATE, "ready");
  av_grid_mark(board, u, STATE, "frontier");
}

// Run every task of the graph with `agents` agents. An edge u -> v says v depends on u; the graph has no
// cycle. failures[u] is how many attempts at task u fail before one succeeds.
static Schedule schedule(AvGraph *g, AvGrid *board, AvQueue *ready, AvTracer *t, const int *durations, int agents,
                         const int *failures) {
  const int n = av_graph_size(g);
  int *waiting = AV_NEW(int, n);  // dependencies of each task that are not done yet
  for (int k = 0; k < av_graph_edge_count(g); k++) waiting[av_graph_edge(g, k).v]++;
  int *left = AV_NEW(int, n);  // failures still to come
  for (int u = 0; u < n; u++) left[u] = failures[u];
  int *tries = AV_NEW(int, n);
  int *start = AV_NEW(int, n);
  int *end = AV_NEW(int, n);
  int *holds = AV_NEW(int, agents);  // the task each agent is working on, -1 if it is idle
  for (int a = 0; a < agents; a++) holds[a] = -1;
  int *until = AV_NEW(int, agents);  // when that task's attempt ends
  int now = 0;
  av_set(t, "time", av_int(now));
  for (int u = 0; u < n; u++) {
    if (waiting[u] == 0) {
      post(g, board, ready, u);
    } else {
      av_grid_set_text(board, u, STATE, "wait");
    }
  }
  int done = 0;
  while (done < n) {
    // Every idle agent claims the task at the head of the shared list.
    for (int a = 0; a < agents; a++) {
      if (holds[a] < 0 && !av_queue_empty(ready)) {
        const int u = av_queue_pop(ready);
        holds[a] = u;
        until[a] = now + durations[u];
        tries[u]++;
        start[u] = now;
        av_graph_mark_node(g, u, "active");
        av_grid_set_text(board, u, STATE, "run");
        av_grid_mark(board, u, STATE, "active");
        av_grid_set(board, u, AGENT, a + 1);
        av_grid_set(board, u, START, now);
        av_grid_set(board, u, TRIES, tries[u]);
      }
    }
    // Nothing changes until an attempt ends: the clock jumps to the earliest end.
    now = -1;
    for (int a = 0; a < agents; a++) {
      if (holds[a] >= 0 && (now < 0 || until[a] < now)) now = until[a];
    }
    av_set(t, "time", av_int(now));
    for (int a = 0; a < agents; a++) {
      if (holds[a] < 0 || until[a] != now) continue;
      const int u = holds[a];
      holds[a] = -1;
      if (left[u] > 0) {  // the attempt failed: back on the list for whoever is free
        left[u]--;
        av_graph_mark_node(g, u, "rejected");
        av_grid_set_text(board, u, STATE, "fail");
        av_grid_mark(board, u, STATE, "rejected");
        av_notef(t, "The attempt at %s fails at time %d: the task goes back on the list", av_graph_label(g, u), now);
        av_queue_push(ready, u);
        continue;
      }
      done++;
      end[u] = now;
      av_graph_mark_node(g, u, "done");
      av_grid_set(board, u, END, now);
      av_grid_set_text(board, u, STATE, "done");
      av_grid_mark(board, u, STATE, "done");
      for (int k = 0; k < av_graph_degree(g, u); k++) {
        const int v = av_graph_neighbor(g, u, k);
        waiting[v]--;
        if (waiting[v] == 0) post(g, board, ready, v);  // its last dependency is done: no longer blocked
      }
    }
  }
  return (Schedule){now, start, end};
}

static const char **labels(const AvGraph *g) {
  const char **out = AV_NEW(const char *, av_graph_size(g));
  for (int u = 0; u < av_graph_size(g); u++) out[u] = av_graph_label(g, u);
  return out;
}

// The finish time with a pool of the given size, worked out without drawing anything.
static int finish_time(const AvJson *input, int agents) {
  AvTracer *quiet = av_tracer_none();
  AvGraph *g = av_graph(quiet, "tasks", av_get(input, "graph"), NULL);
  AvGrid *board = av_table(quiet, "board", labels(g), av_graph_size(g), BOARD_COLUMNS, 5);
  AvQueue *ready = av_queue(quiet, "task list", NULL);
  return schedule(g, board, ready, quiet, av_as_ints(av_get(input, "durations")), agents,
                  av_as_ints(av_get(input, "failures")))
      .finish;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Ready");
  av_legend(t, "active", "Running");
  av_legend(t, "done", "Done");
  av_legend(t, "rejected", "Failed");
  av_legend(t, "path", "This run");
  AvGraph *g = av_graph(t, "tasks", av_get(input, "graph"), NULL);
  const int n = av_graph_size(g);
  AvGrid *board = av_table(t, "board", labels(g), n, BOARD_COLUMNS, 5);
  AvQueue *ready = av_queue(t, "task list", "tasks");
  const int agents = (int)av_get_int(input, "agents");
  schedule(g, board, ready, t, av_as_ints(av_get(input, "durations")), agents, av_as_ints(av_get(input, "failures")));
  // The same plan with pools of other sizes.
  static const char *const pools[] = {"1 agent", "2 agents", "3 agents", "no limit"};
  static const char *const finish_column[] = {"finish time"};
  AvGrid *pool = av_table(t, "pool", pools, 4, finish_column, 1);
  for (int k = 1; k <= 3; k++) {
    av_grid_set(pool, k - 1, 0, finish_time(input, k));
    if (k == agents) av_grid_mark(pool, k - 1, 0, "path");
  }
  const int shortest = finish_time(input, n);  // an agent for every task: only the dependencies hold anything back
  av_grid_set(pool, 3, 0, shortest);
  av_notef(t,
           "With an agent for every task the plan still takes %d: the chains of dependent tasks, not the size of the "
           "pool, set that floor",
           shortest);
}

ALGOVIZ_TOPIC("agents/task-graph-scheduling", run);

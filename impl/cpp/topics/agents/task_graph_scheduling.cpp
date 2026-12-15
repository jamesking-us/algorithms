// Task graph and shared task list: tasks with durations and dependencies, and a pool of agents that
// claim work from one shared list. A task goes on the list when everything it depends on is done; an
// idle agent takes the task at the head of the list; the clock jumps to the next finish. A task whose
// attempt fails goes back on the list. The agents are stand-ins: a task simply takes its duration.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int STATE = 0, AGENT = 1, START = 2, END = 3, TRIES = 4;  // the columns of the board

struct Schedule {
  int finish;              // when the last task ends
  std::vector<int> start;  // for every task, the start of its successful attempt
  std::vector<int> end;
};

// Put a task that nothing blocks any more on the shared list.
void post(TracedGraph& g, TracedGrid& board, TracedQueue& ready, int u) {
  ready.push(u);
  g.mark_node(u, "frontier");
  board.set_text(u, STATE, "ready");
  board.mark(u, STATE, "frontier");
}

// Run every task of the graph with `agents` agents. An edge u -> v says v depends on u; the graph has no
// cycle. failures[u] is how many attempts at task u fail before one succeeds.
Schedule schedule(TracedGraph& g, TracedGrid& board, TracedQueue& ready, Tracer& t, const std::vector<int>& durations,
                  int agents, const std::vector<int>& failures) {
  const int n = g.size();
  std::vector<int> waiting(n, 0);  // dependencies of each task that are not done yet
  for (const auto& edge : g.edges()) waiting[edge.v]++;
  std::vector<int> left = failures;  // failures still to come
  std::vector<int> tries(n, 0);
  std::vector<int> start(n, 0);
  std::vector<int> end(n, 0);
  std::vector<int> holds(agents, -1);  // the task each agent is working on, -1 if it is idle
  std::vector<int> until(agents, 0);   // when that task's attempt ends
  int time = 0;
  t.set("time", time);
  for (int u = 0; u < n; u++) {
    if (waiting[u] == 0) {
      post(g, board, ready, u);
    } else {
      board.set_text(u, STATE, "wait");
    }
  }
  int done = 0;
  while (done < n) {
    // Every idle agent claims the task at the head of the shared list.
    for (int a = 0; a < agents; a++) {
      if (holds[a] < 0 && !ready.empty()) {
        const int u = ready.pop();
        holds[a] = u;
        until[a] = time + durations[u];
        tries[u]++;
        start[u] = time;
        g.mark_node(u, "active");
        board.set_text(u, STATE, "run");
        board.mark(u, STATE, "active");
        board.set(u, AGENT, a + 1);
        board.set(u, START, time);
        board.set(u, TRIES, tries[u]);
      }
    }
    // Nothing changes until an attempt ends: the clock jumps to the earliest end.
    time = -1;
    for (int a = 0; a < agents; a++) {
      if (holds[a] >= 0 && (time < 0 || until[a] < time)) time = until[a];
    }
    t.set("time", time);
    for (int a = 0; a < agents; a++) {
      if (holds[a] < 0 || until[a] != time) continue;
      const int u = holds[a];
      holds[a] = -1;
      if (left[u] > 0) {  // the attempt failed: back on the list for whoever is free
        left[u]--;
        g.mark_node(u, "rejected");
        board.set_text(u, STATE, "fail");
        board.mark(u, STATE, "rejected");
        t.note("The attempt at " + g.label(u) + " fails at time " + std::to_string(time) +
               ": the task goes back on the list");
        ready.push(u);
        continue;
      }
      done++;
      end[u] = time;
      g.mark_node(u, "done");
      board.set(u, END, time);
      board.set_text(u, STATE, "done");
      board.mark(u, STATE, "done");
      for (int v : g.neighbors(u)) {
        waiting[v]--;
        if (waiting[v] == 0) post(g, board, ready, v);  // its last dependency is done: no longer blocked
      }
    }
  }
  return {time, start, end};
}

std::vector<std::string> labels(const TracedGraph& g) {
  std::vector<std::string> out;
  for (int u = 0; u < g.size(); u++) out.push_back(g.label(u));
  return out;
}

// The finish time with a pool of the given size, worked out without drawing anything.
int finish_time(const Json& input, int agents) {
  Tracer quiet = Tracer::none();
  TracedGraph g = quiet.graph("tasks", input["graph"]);
  TracedGrid board = quiet.table("board", labels(g), {"state", "agent", "start", "end", "tries"});
  TracedQueue ready = quiet.queue("task list");
  return schedule(g, board, ready, quiet, input["durations"].as_int_vector(), agents, input["failures"].as_int_vector())
      .finish;
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Ready");
  t.legend("active", "Running");
  t.legend("done", "Done");
  t.legend("rejected", "Failed");
  t.legend("path", "This run");
  TracedGraph g = t.graph("tasks", input["graph"]);
  const int n = g.size();
  TracedGrid board = t.table("board", labels(g), {"state", "agent", "start", "end", "tries"});
  TracedQueue ready = t.queue("task list", "tasks");
  const int agents = static_cast<int>(input["agents"].as_int());
  schedule(g, board, ready, t, input["durations"].as_int_vector(), agents, input["failures"].as_int_vector());
  // The same plan with pools of other sizes.
  TracedGrid pool = t.table("pool", {"1 agent", "2 agents", "3 agents", "no limit"}, {"finish time"});
  for (int k = 1; k <= 3; k++) {
    pool.set(k - 1, 0, finish_time(input, k));
    if (k == agents) pool.mark(k - 1, 0, "path");
  }
  const int shortest = finish_time(input, n);  // an agent for every task: only the dependencies hold anything back
  pool.set(3, 0, shortest);
  t.note("With an agent for every task the plan still takes " + std::to_string(shortest) +
         ": the chains of dependent tasks, not the size of the pool, set that floor");
}

ALGOVIZ_TOPIC("agents/task-graph-scheduling", run)

}  // namespace

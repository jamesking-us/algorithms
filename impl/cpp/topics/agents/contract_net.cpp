// Contract-net task allocation: a manager announces each task to every worker agent, the workers that
// can do it bid the time at which they would finish it, and the manager awards the task to the earliest
// bid. A worker that already holds as many tasks as it will take declines. The schedule is then compared
// with two allocations that use no bids: dealing the tasks round robin, and dealing them round robin
// while idle workers steal queued tasks from busy ones.
//
// No language model runs here: each worker's estimate is a scripted cost per unit of work, which may
// differ from what the work really costs it.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int MANAGER = 0;  // node 0 of the graph; worker w is node w + 1

struct Worker {
  std::string name;
  std::vector<int> cost;    // ticks per unit of each kind of task; 0 means it lacks the skill
  std::vector<int> claims;  // what it believes those costs are, and bids with

  bool can(int kind) const { return cost[static_cast<std::size_t>(kind)] > 0; }
};

struct Task {
  int kind;
  int size;
};

using Queues = std::vector<std::vector<int>>;

// When a worker believes it will finish its queue.
int promised_finish(const Worker& worker, const std::vector<Task>& tasks, const std::vector<int>& queue) {
  int total = 0;
  for (int i : queue) {
    const Task& task = tasks[static_cast<std::size_t>(i)];
    total += task.size * worker.claims[static_cast<std::size_t>(task.kind)];
  }
  return total;
}

// Deal the tasks in turn to the next worker that has the skill. Return each worker's queue.
Queues round_robin(const std::vector<Worker>& workers, const std::vector<Task>& tasks) {
  Queues queues(workers.size());
  std::size_t turn = 0;
  for (std::size_t i = 0; i < tasks.size(); i++) {
    while (!workers[turn % workers.size()].can(tasks[i].kind)) turn++;
    queues[turn % workers.size()].push_back(static_cast<int>(i));
    turn++;
  }
  return queues;
}

// When each worker finishes its queue, at its real costs.
std::vector<int> finish_times(const std::vector<Worker>& workers, const std::vector<Task>& tasks, const Queues& queues) {
  std::vector<int> out;
  for (std::size_t w = 0; w < workers.size(); w++) {
    int total = 0;
    for (int i : queues[w]) {
      const Task& task = tasks[static_cast<std::size_t>(i)];
      total += task.size * workers[w].cost[static_cast<std::size_t>(task.kind)];
    }
    out.push_back(total);
  }
  return out;
}

// Deal round robin, then let a worker whose queue is empty take the last task from the longest queue it
// has the skill for. Return when the last task finishes.
int work_stealing(const std::vector<Worker>& workers, const std::vector<Task>& tasks) {
  Queues queues = round_robin(workers, tasks);
  std::size_t n = workers.size();
  std::vector<int> free_at(n, 0);
  std::vector<bool> retired(n, false);
  while (std::find(retired.begin(), retired.end(), false) != retired.end()) {
    std::size_t w = n;
    for (std::size_t v = 0; v < n; v++) {
      if (!retired[v] && (w == n || free_at[v] < free_at[w])) w = v;
    }
    int task;
    if (!queues[w].empty()) {
      task = queues[w].front();
      queues[w].erase(queues[w].begin());
    } else {
      int victim = -1;
      for (std::size_t v = 0; v < n; v++) {
        if (!queues[v].empty() && workers[w].can(tasks[static_cast<std::size_t>(queues[v].back())].kind) &&
            (victim < 0 || queues[v].size() > queues[static_cast<std::size_t>(victim)].size())) {
          victim = static_cast<int>(v);
        }
      }
      if (victim < 0) {
        retired[w] = true;  // nothing left that it can do
        continue;
      }
      task = queues[static_cast<std::size_t>(victim)].back();
      queues[static_cast<std::size_t>(victim)].pop_back();
    }
    const Task& t = tasks[static_cast<std::size_t>(task)];
    free_at[w] += t.size * workers[w].cost[static_cast<std::size_t>(t.kind)];
  }
  return *std::max_element(free_at.begin(), free_at.end());
}

// Announce every task in order and award it to the earliest bid. Return each worker's tasks and the
// number of messages sent.
std::pair<Queues, int> contract_net(TracedGraph& g, TracedGrid& bids, const std::vector<Worker>& workers,
                                    const std::vector<Task>& tasks, const std::vector<std::string>& names, int capacity,
                                    Tracer& t) {
  Queues queues(workers.size());
  std::vector<int> promised(workers.size(), 0);  // when each worker believes it will be done with what it has won
  int messages = 0;
  int n = static_cast<int>(workers.size());
  for (int i = 0; i < static_cast<int>(tasks.size()); i++) {
    const Task& task = tasks[static_cast<std::size_t>(i)];
    t.set("announced", names[static_cast<std::size_t>(i)]);
    g.mark_node(MANAGER, "active");
    messages += n;
    int best = -1;
    int best_bid = 0;
    for (int w = 0; w < n; w++) {
      const Worker& worker = workers[static_cast<std::size_t>(w)];
      if (!worker.can(task.kind)) {
        bids.set_text(i, w, "-");
        continue;
      }
      if (static_cast<int>(queues[static_cast<std::size_t>(w)].size()) >= capacity) {
        bids.set_text(i, w, "busy");
        g.label_edge(MANAGER, w + 1, "busy");
        messages++;
        continue;
      }
      int bid = promised[static_cast<std::size_t>(w)] + task.size * worker.claims[static_cast<std::size_t>(task.kind)];
      bids.set(i, w, bid);
      g.label_edge(MANAGER, w + 1, "bid " + std::to_string(bid));
      messages++;
      if (best < 0 || bid < best_bid) {
        best = w;
        best_bid = bid;
      }
    }
    if (best < 0) {  // every worker that could do it is full: give it to the one that will be free first
      for (int w = 0; w < n; w++) {
        if (workers[static_cast<std::size_t>(w)].can(task.kind) &&
            (best < 0 || promised[static_cast<std::size_t>(w)] < promised[static_cast<std::size_t>(best)])) {
          best = w;
        }
      }
      const Worker& chosen = workers[static_cast<std::size_t>(best)];
      best_bid = promised[static_cast<std::size_t>(best)] + task.size * chosen.claims[static_cast<std::size_t>(task.kind)];
      t.note("Every worker that can do " + names[static_cast<std::size_t>(i)] + " is busy: the manager waits for " +
             chosen.name + ", the first to free up");
      bids.set(i, best, best_bid);
    }
    bids.mark(i, best, "done");
    g.label_edge(MANAGER, best + 1, "award " + names[static_cast<std::size_t>(i)]);
    messages++;
    queues[static_cast<std::size_t>(best)].push_back(i);
    promised[static_cast<std::size_t>(best)] = best_bid;
    g.set_value(best + 1, best_bid);
    t.set("messages", messages);
  }
  g.mark_node(MANAGER, "done");
  return {queues, messages};
}

// Run the contract net, then compare it with round robin and work stealing. Return the three finishing
// times of the last task, in that order.
std::vector<int> allocate(TracedGraph& g, const std::vector<Worker>& workers, const std::vector<Task>& tasks,
                          const std::vector<std::string>& names, int capacity, Tracer& t) {
  std::vector<std::string> columns;
  for (const Worker& w : workers) columns.push_back(w.name);
  TracedGrid bids = t.table("bids", names, columns);
  auto [queues, messages] = contract_net(g, bids, workers, tasks, names, capacity, t);
  std::vector<int> actual = finish_times(workers, tasks, queues);
  for (std::size_t w = 0; w < workers.size(); w++) {
    int node = static_cast<int>(w) + 1;
    g.set_value(node, actual[w]);
    int promised = promised_finish(workers[w], tasks, queues[w]);
    if (actual[w] > promised) {
      g.mark_node(node, "rejected");
      t.note(workers[w].name + " promised to finish at " + std::to_string(promised) + " but takes until " +
             std::to_string(actual[w]) + ": its estimates were too low");
    }
  }
  std::vector<int> dealt = finish_times(workers, tasks, round_robin(workers, tasks));
  std::vector<int> makespans = {*std::max_element(actual.begin(), actual.end()),
                                *std::max_element(dealt.begin(), dealt.end()), work_stealing(workers, tasks)};
  TracedArray chart = t.labelled_array("last task done", makespans, {"contract net", "round robin", "work stealing"});
  int best = *std::min_element(makespans.begin(), makespans.end());
  for (int k = 0; k < 3; k++) {
    if (makespans[static_cast<std::size_t>(k)] == best) chart.mark(k, "done");
  }
  t.note("Last task done at tick " + std::to_string(makespans[0]) + " with the contract net, " +
         std::to_string(makespans[1]) + " round robin, " + std::to_string(makespans[2]) +
         " with work stealing. The contract net sent " + std::to_string(messages) + " messages; dealing sends " +
         std::to_string(tasks.size()));
  return makespans;
}

void run(const Json& input, Tracer& t) {
  t.legend("active", "Announcing");
  t.legend("done", "Awarded");
  t.legend("rejected", "Late");
  std::vector<std::string> kinds;
  for (const Json& k : input["kinds"].as_array()) kinds.push_back(k.as_string());
  std::vector<Worker> workers;
  for (const Json& spec : input["workers"].as_array()) {
    std::vector<int> cost = spec["cost"].as_int_vector();
    std::vector<int> claims = spec.contains("claims") ? spec["claims"].as_int_vector() : cost;
    workers.push_back({spec["name"].as_string(), cost, claims});
  }
  std::vector<Task> tasks;
  std::vector<std::string> names;
  for (const Json& task : input["tasks"].as_array()) {
    const std::string& kind = task["kind"].as_string();
    int size = static_cast<int>(task["size"].as_int());
    int index = static_cast<int>(std::find(kinds.begin(), kinds.end(), kind) - kinds.begin());
    tasks.push_back({index, size});
    names.push_back(task["name"].as_string() + " " + kind + " " + std::to_string(size));
  }
  TracedGraph g = t.graph("agents", input["graph"]);
  allocate(g, workers, tasks, names, static_cast<int>(input["capacity"].as_int()), t);
}

ALGOVIZ_TOPIC("agents/contract-net", run)

}  // namespace

// Work stealing: every worker has its own double-ended queue of tasks. A worker takes tasks from the
// front of its own queue, and puts the subtasks a task spawns there too. A worker with nothing to do picks
// another worker at random and steals the task at the back of that worker's queue. The same workload is
// then run with no stealing and with one queue shared by all, to compare the finish times. The tasks are
// stand-ins: each takes its given number of time units and may spawn further tasks when it ends.
#include <algorithm>
#include <cstdint>
#include <deque>
#include <numeric>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A worker's queue as a row of the table. Slot 0 is the back, where thieves take; the owner pushes and
// takes at the other end. Slots count from the right-hand side of the row, so the front of the queue is
// its left-most task.
class Deque {
 public:
  Deque(TracedGrid& table, int row) : table_(&table), row_(row) {}

  bool empty() const { return tasks_.empty(); }
  int widest() const { return widest_; }  // the most slots ever in use

  void push_front(int task) {
    if (tasks_.empty()) back_ = 0;  // an empty queue starts again at the edge
    const int slot = back_ + static_cast<int>(tasks_.size());
    tasks_.push_back(task);
    widest_ = std::max(widest_, slot + 1);
    table_->set(row_, column(slot), task + 1);
  }

  int take_front() {
    const int task = tasks_.back();
    tasks_.pop_back();
    table_->clear(row_, column(back_ + static_cast<int>(tasks_.size())));
    return task;
  }

  int steal_back() {
    table_->get(row_, column(back_));  // the thief looks at the far end of the queue
    table_->clear(row_, column(back_));
    back_++;
    const int task = tasks_.front();
    tasks_.pop_front();
    return task;
  }

 private:
  int column(int slot) const { return table_->cols() - 1 - slot; }

  TracedGrid* table_;
  int row_;
  std::deque<int> tasks_;  // back first
  int back_ = 0;           // the slot of the task at the back
  int widest_ = 0;
};

struct Workload {
  std::vector<int> durations;
  std::vector<std::vector<int>> spawns;  // the tasks each task spawns when it ends
  std::vector<std::vector<int>> start;   // each worker's tasks, front first
  std::uint64_t seed;
};

struct Finished {
  int time;
  int steals;
  int widest;  // the most slots any queue needed
};

// Run every task. `mode` is "steal", "none" (a worker with an empty queue stays idle) or "shared" (one
// queue for all, served in order). Time moves in units: in each, the idle workers look for work in turn,
// then every busy worker works one unit.
Finished simulate(TracedGrid& queues, TracedGrid& timeline, Tracer& t, const Workload& work, const std::string& mode,
                  Prng& prng) {
  const int workers = static_cast<int>(work.start.size());
  std::vector<Deque> deques;
  for (int w = 0; w < workers; w++) deques.emplace_back(queues, w);
  std::deque<int> shared;
  int left = 0;  // tasks not finished yet
  for (std::size_t w = 0; w < work.start.size(); w++) {
    const std::vector<int>& tasks = work.start[w];
    if (mode == "shared") {
      shared.insert(shared.end(), tasks.begin(), tasks.end());
    } else {
      for (auto task = tasks.rbegin(); task != tasks.rend(); ++task) {  // the first of the list ends up at the front
        deques[w].push_front(*task);
      }
    }
    left += static_cast<int>(tasks.size());
  }
  std::vector<int> running(work.start.size(), -1);
  std::vector<int> remaining(work.start.size(), 0);
  std::vector<bool> stolen(work.start.size(), false);
  int steals = 0;
  int misses = 0;  // attempts to steal from a worker whose queue was empty
  int time = 0;
  while (left > 0) {
    t.set("time", time);
    for (int w = 0; w < workers; w++) {
      const std::size_t me = static_cast<std::size_t>(w);
      if (running[me] >= 0) continue;
      int task = -1;
      stolen[me] = false;
      if (mode == "shared") {
        if (!shared.empty()) {
          task = shared.front();
          shared.pop_front();
        }
      } else if (!deques[me].empty()) {
        task = deques[me].take_front();
      } else if (mode == "steal" && workers > 1) {
        int victim = prng.next_int(workers - 1);  // any worker but itself
        if (victim >= w) victim++;
        Deque& other = deques[static_cast<std::size_t>(victim)];
        if (!other.empty()) {
          task = other.steal_back();
          stolen[me] = true;
          steals++;
          t.set("steals", steals);
        } else {
          misses++;
          t.set("failed steal attempts", misses);
        }
      }
      if (task >= 0) {
        running[me] = task;
        remaining[me] = work.durations[static_cast<std::size_t>(task)];
      }
    }
    for (int w = 0; w < workers; w++) {
      const std::size_t me = static_cast<std::size_t>(w);
      const int task = running[me];
      if (task < 0) continue;
      timeline.set(w, time, task + 1);
      timeline.mark(w, time, stolen[me] ? "frontier" : "done");
      remaining[me]--;
      if (remaining[me] > 0) continue;
      running[me] = -1;
      left--;
      for (int child : work.spawns[static_cast<std::size_t>(task)]) {
        left++;  // subtasks go to the front of the queue of the worker that made them
        if (mode == "shared") {
          shared.push_back(child);
        } else {
          deques[me].push_front(child);
        }
      }
    }
    time++;
  }
  int widest = 0;
  for (const Deque& deque : deques) widest = std::max(widest, deque.widest());
  return {time, steals, widest};
}

// The same simulation with nothing drawn, in tables large enough for any run: a queue never holds more
// than every task, and some worker is busy in every time unit.
Finished dry_run(const Workload& work, const std::string& mode) {
  Tracer quiet = Tracer::none();
  const std::vector<std::string> workers(work.start.size(), "");
  const int total = std::accumulate(work.durations.begin(), work.durations.end(), 0);
  TracedGrid queues = quiet.table("queues", workers, std::vector<std::string>(work.durations.size(), ""));
  TracedGrid timeline = quiet.table("timeline", workers, std::vector<std::string>(static_cast<std::size_t>(total), ""));
  Prng prng(work.seed);
  return simulate(queues, timeline, quiet, work, mode, prng);
}

std::vector<std::string> numbered(const std::string& name, int count) {
  std::vector<std::string> labels;
  for (int k = 0; k < count; k++) labels.push_back(name + std::to_string(k + 1));
  return labels;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Own task");
  t.legend("frontier", "Stolen task");
  t.legend("path", "This run");
  Workload work{input["durations"].as_int_vector(), {}, {}, static_cast<std::uint64_t>(input["seed"].as_int())};
  for (const Json& children : input["spawns"].as_array()) work.spawns.push_back(children.as_int_vector());
  for (const Json& tasks : input["queues"].as_array()) work.start.push_back(tasks.as_int_vector());
  const int workers = static_cast<int>(work.start.size());
  const Finished sized = dry_run(work, "steal");  // how large the two tables must be
  TracedGrid queues =
      t.table("queues", numbered("queue ", workers), std::vector<std::string>(static_cast<std::size_t>(sized.widest), ""));
  std::vector<std::string> units;
  for (int s = 0; s < sized.time; s++) units.push_back(std::to_string(s));
  TracedGrid timeline = t.table("timeline", numbered("worker ", workers), units);
  t.set("steals", 0);
  t.set("failed steal attempts", 0);
  Prng prng(work.seed);
  const Finished stealing = simulate(queues, timeline, t, work, "steal", prng);
  TracedGrid compare = t.table("finish time", {"work stealing", "no stealing", "one shared queue"}, {"time"});
  compare.set(0, 0, stealing.time);
  compare.mark(0, 0, "path");
  const int alone = dry_run(work, "none").time;
  compare.set(1, 0, alone);
  const int together = dry_run(work, "shared").time;
  compare.set(2, 0, together);
  t.note("With " + std::to_string(stealing.steals) + (stealing.steals == 1 ? " steal" : " steals") +
         " the work is done at time " + std::to_string(stealing.time) + ". Without stealing it takes " +
         std::to_string(alone) + "; one shared queue takes " + std::to_string(together) +
         ", but every take from it is a point where the workers contend");
}

ALGOVIZ_TOPIC("agents/work-stealing", run)

}  // namespace

// Multilevel feedback queue: several ready queues, each with a longer quantum than the one above.
// A job that uses its whole quantum moves down a queue; one that stops early to wait for I/O
// stays where it is; every so often all jobs are boosted back to the top.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

struct Job {
  int arrival;
  std::vector<int> bursts;  // CPU bursts, with a wait for I/O between each two
  int io;                   // how long each wait for I/O lasts
};

// Time enough for every job to finish: the CPU only idles before the last arrival or
// while some job waits for I/O.
int horizon(const std::vector<Job>& jobs) {
  int total = 0;
  for (const Job& job : jobs) total = std::max(total, job.arrival);
  for (const Job& job : jobs) {
    for (int burst : job.bursts) total += burst;
    total += job.io * (static_cast<int>(job.bursts.size()) - 1);
  }
  return total;
}

// Run every job to completion. Row j of the Gantt chart shows, in each time unit job j runs,
// the queue it was taken from. A boost every `boost` units (0 for never) lifts every job to
// queue 0. Return each job's completion time.
std::vector<int> mlfq(const std::vector<Job>& jobs, const std::vector<int>& quanta, int boost, int columns, Tracer& t) {
  const int n = static_cast<int>(jobs.size());
  const int levels = static_cast<int>(quanta.size());
  std::vector<std::string> names;
  for (int j = 0; j < n; j++) names.push_back("P" + std::to_string(j + 1));
  std::vector<std::string> times;
  for (int time = 0; time < columns; time++) times.push_back(std::to_string(time));
  TracedGrid gantt = t.table("gantt", names, times);
  std::vector<TracedQueue> queues;
  for (int k = 0; k < levels; k++) queues.push_back(t.queue("queue " + std::to_string(k)));
  std::vector<int> level(static_cast<std::size_t>(n), 0);  // the queue each job belongs to
  std::vector<int> burst(static_cast<std::size_t>(n), 0);  // which of its CPU bursts each job is on
  std::vector<int> left;                                    // units left in the current burst
  for (const Job& job : jobs) left.push_back(job.bursts[0]);
  std::vector<int> wake(static_cast<std::size_t>(n), -1);  // when a job waiting for I/O becomes ready again, or -1
  std::vector<int> completion(static_cast<std::size_t>(n), 0);
  int time = 0;
  int finished = 0;
  int running = -1;  // the job on the CPU, or -1
  int used = 0;      // units of its quantum the running job has used
  while (finished < n) {
    if (boost > 0 && time > 0 && time % boost == 0) {
      t.note("Time " + std::to_string(time) + ": priority boost, every job goes back to queue 0");
      for (int k = 1; k < levels; k++) {
        while (!queues[k].empty()) {
          int lifted = queues[k].pop();
          queues[0].push(lifted);
        }
      }
      std::fill(level.begin(), level.end(), 0);
      used = 0;
    }
    for (int j = 0; j < n; j++) {
      if (jobs[j].arrival == time || wake[j] == time) {  // arrives, or its I/O is done
        wake[j] = -1;
        queues[level[j]].push(j + 1);
      }
    }
    // A job in a higher queue takes the CPU at once; the running job keeps its queue.
    if (running >= 0) {
      for (int k = 0; k < level[running]; k++) {
        if (!queues[k].empty()) {
          t.note("A job is waiting in queue " + std::to_string(k) + ", above P" + std::to_string(running + 1) +
                 ": preempt P" + std::to_string(running + 1));
          queues[level[running]].push(running + 1);
          running = -1;
          break;
        }
      }
    }
    if (running < 0) {
      for (int k = 0; k < levels; k++) {
        if (!queues[k].empty()) {
          running = queues[k].pop() - 1;
          used = 0;
          break;
        }
      }
    }
    if (running < 0) {
      time++;  // every job is waiting for I/O or has not arrived
      continue;
    }

    gantt.set(running, time, level[running]);
    gantt.mark(running, time, "visited");
    left[running]--;
    used++;
    time++;
    const Job& job = jobs[running];
    if (left[running] == 0) {
      burst[running]++;
      if (burst[running] == static_cast<int>(job.bursts.size())) {
        gantt.mark(running, time - 1, "done");
        completion[running] = time;
        finished++;
      } else {
        // It gives up the CPU to wait for I/O, so it stays in its queue.
        left[running] = job.bursts[burst[running]];
        wake[running] = time + job.io;
        if (burst[running] == 1) {
          t.note("P" + std::to_string(running + 1) + " stops to wait for I/O, so it stays in queue " +
                 std::to_string(level[running]));
        }
      }
      running = -1;
    } else if (used == quanta[level[running]]) {
      if (level[running] < levels - 1) {
        level[running]++;
        t.note("P" + std::to_string(running + 1) + " used its whole quantum of " + std::to_string(used) +
               ": down to queue " + std::to_string(level[running]));
      }
      queues[level[running]].push(running + 1);
      running = -1;
    }
  }
  return completion;
}

void run(const Json& input, Tracer& t) {
  std::vector<Job> jobs;
  for (const Json& job : input["jobs"].as_array()) {
    jobs.push_back({static_cast<int>(job["arrival"].as_int()), job["bursts"].as_int_vector(),
                    static_cast<int>(job["io"].as_int())});
  }
  std::vector<int> quanta = input["quanta"].as_int_vector();
  int boost = static_cast<int>(input["boost"].as_int());
  std::string shown;
  for (std::size_t k = 0; k < quanta.size(); k++) shown += (k > 0 ? " " : "") + std::to_string(quanta[k]);
  t.set("quanta", shown);
  if (boost > 0) {
    t.set("boost every", boost);
  } else {
    t.set("boost every", "never");
  }
  // A first run that records nothing finds how many time units the chart needs.
  Tracer silent = Tracer::none();
  std::vector<int> finish = mlfq(jobs, quanta, boost, horizon(jobs), silent);
  int end = *std::max_element(finish.begin(), finish.end());
  mlfq(jobs, quanta, boost, end, t);
}

ALGOVIZ_TOPIC("systems/multilevel-feedback-queue", run)

}  // namespace

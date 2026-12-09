// CPU scheduling: first come first served, shortest job first and shortest remaining time
// first, run on the same jobs and drawn as one Gantt chart.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

struct Job {
  int arrival;
  int burst;
};

const std::vector<std::string> kPolicies = {"FCFS", "SJF", "SRTF"};

// When the last job finishes. None of the three policies idles while a job is waiting,
// so it is the same for all of them.
int finish_time(const std::vector<Job>& jobs) {
  std::vector<std::pair<int, int>> sorted;
  for (const Job& job : jobs) sorted.emplace_back(job.arrival, job.burst);
  std::sort(sorted.begin(), sorted.end());
  int time = 0;
  for (const auto& [arrival, burst] : sorted) {
    time = std::max(time, arrival) + burst;
  }
  return time;
}

// The key the ready queue is ordered by: what each policy means by "next".
int priority(const std::string& policy, int arrival, int burst, int remaining) {
  if (policy == "FCFS") return arrival;
  if (policy == "SJF") return burst;
  return remaining;
}

// Run every job to completion under policy number `row`, one time unit at a time, writing
// the job that holds the CPU into that row of the Gantt chart and each job's times into that
// column of the two tables. Return each job's waiting time.
std::vector<int> schedule(const std::vector<Job>& jobs, int row, TracedGrid& gantt, TracedGrid& waiting,
                          TracedGrid& turnarounds, TracedPriorityQueue& ready, Tracer& t) {
  const std::string& policy = kPolicies[static_cast<std::size_t>(row)];
  const int n = static_cast<int>(jobs.size());
  std::vector<int> remaining;
  for (const Job& job : jobs) remaining.push_back(job.burst);
  std::vector<int> waits(static_cast<std::size_t>(n), 0);
  int time = 0;
  int running = -1;  // the job on the CPU, or -1
  int finished = 0;
  while (finished < n) {
    for (int j = 0; j < n; j++) {
      if (jobs[j].arrival == time) {  // job j arrives: it joins the ready queue
        ready.push(j + 1, priority(policy, jobs[j].arrival, jobs[j].burst, remaining[j]));
      }
    }
    // Only SRTF takes the CPU away from a running job, and only for strictly less work left.
    if (running >= 0 && policy == "SRTF" && !ready.empty() && ready.min_priority() < remaining[running]) {
      t.note("The front of the ready queue needs " + std::to_string(static_cast<int>(ready.min_priority())) +
             " units, fewer than the " + std::to_string(remaining[running]) + " P" + std::to_string(running + 1) +
             " has left: preempt P" + std::to_string(running + 1));
      ready.push(running + 1, remaining[running]);
      running = -1;
    }
    if (running < 0 && !ready.empty()) {
      running = ready.pop() - 1;
    }
    if (running < 0) {
      time++;  // nothing has arrived: the CPU idles
      continue;
    }

    gantt.set(row, time, running + 1);
    gantt.mark(row, time, "visited");
    remaining[running]--;
    time++;
    if (remaining[running] == 0) {
      int turnaround = time - jobs[running].arrival;
      waits[running] = turnaround - jobs[running].burst;  // time spent ready but not running
      gantt.mark(row, time - 1, "done");
      waiting.set(running, row, waits[running]);
      turnarounds.set(running, row, turnaround);
      finished++;
      running = -1;
    }
  }
  int total = 0;
  for (int wait : waits) total += wait;
  t.set(policy + " average wait", static_cast<double>(total) / n);
  return waits;
}

// Schedule the jobs under each policy in turn. Return the waiting times, one list per policy.
std::vector<std::vector<int>> compare(const std::vector<Job>& jobs, Tracer& t) {
  const int n = static_cast<int>(jobs.size());
  std::vector<std::string> described;
  std::vector<std::string> names;
  for (int j = 0; j < n; j++) {
    described.push_back("P" + std::to_string(j + 1) + " arrives at " + std::to_string(jobs[j].arrival) + ", needs " +
                        std::to_string(jobs[j].burst));
    names.push_back("P" + std::to_string(j + 1));
  }
  TracedGrid waiting = t.table("waiting time", described, kPolicies);
  TracedGrid turnarounds = t.table("turnaround time", names, kPolicies);
  std::vector<std::string> times;
  for (int time = 0; time < finish_time(jobs); time++) times.push_back(std::to_string(time));
  TracedGrid gantt = t.table("gantt", kPolicies, times);
  TracedPriorityQueue ready = t.priority_queue("ready");

  std::vector<std::vector<int>> waits;
  const std::vector<std::string> explanations = {
      "First come, first served: the ready queue is ordered by arrival time",
      "Shortest job first: ordered by burst length, and a running job is never interrupted",
      "Shortest remaining time first: ordered by time left, and a newcomer with less left preempts",
  };
  for (int row = 0; row < static_cast<int>(kPolicies.size()); row++) {
    t.note(explanations[static_cast<std::size_t>(row)]);
    waits.push_back(schedule(jobs, row, gantt, waiting, turnarounds, ready, t));
  }
  return waits;
}

void run(const Json& input, Tracer& t) {
  std::vector<Job> jobs;
  for (const Json& job : input["jobs"].as_array()) {
    jobs.push_back({static_cast<int>(job[0].as_int()), static_cast<int>(job[1].as_int())});
  }
  compare(jobs, t);
}

ALGOVIZ_TOPIC("systems/cpu-scheduling", run)

}  // namespace

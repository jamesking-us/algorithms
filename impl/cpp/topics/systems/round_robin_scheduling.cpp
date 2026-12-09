// Round-robin scheduling: each ready job in turn gets the CPU for at most one quantum, then
// goes to the back of the queue.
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

// When the last job finishes: the CPU idles only while no job has arrived.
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

// Jobs that arrive at this time join the back of the ready queue, in input order.
void admit(const std::vector<Job>& jobs, int time, TracedQueue& ready) {
  for (int j = 0; j < static_cast<int>(jobs.size()); j++) {
    if (jobs[j].arrival == time) {
      ready.push(j + 1);
    }
  }
}

// Run every job to completion. Row j of the Gantt chart shows, in each time unit job j runs,
// how much work it has left. Return each job's completion time.
std::vector<int> round_robin(const std::vector<Job>& jobs, int quantum, Tracer& t) {
  const int n = static_cast<int>(jobs.size());
  std::vector<std::string> names;
  for (int j = 0; j < n; j++) names.push_back("P" + std::to_string(j + 1));
  std::vector<std::string> times;
  for (int time = 0; time < finish_time(jobs); time++) times.push_back(std::to_string(time));
  TracedGrid gantt = t.table("gantt", names, times);
  TracedQueue ready = t.queue("ready");
  std::vector<int> remaining;
  for (const Job& job : jobs) remaining.push_back(job.burst);
  std::vector<int> completion(static_cast<std::size_t>(n), 0);
  int time = 0;
  int finished = 0;
  int last = -1;  // the job that ran most recently
  int switches = 0;
  t.set("context switches", switches);
  admit(jobs, time, ready);
  while (finished < n) {
    if (ready.empty()) {
      time++;  // nothing is ready: the CPU idles
      admit(jobs, time, ready);
      continue;
    }
    int job = ready.pop() - 1;
    if (last >= 0 && last != job) {
      switches++;  // save one job's registers, load another's
      t.set("context switches", switches);
    }
    last = job;

    int slice = std::min(quantum, remaining[job]);
    for (int unit = 0; unit < slice; unit++) {
      remaining[job]--;
      gantt.set(job, time, remaining[job]);
      gantt.mark(job, time, "visited");
      time++;
      admit(jobs, time, ready);  // a job arriving now queues ahead of the one being preempted
    }

    if (remaining[job] > 0) {
      ready.push(job + 1);  // the quantum is used up: back of the queue
    } else {
      gantt.mark(job, time - 1, "done");
      completion[job] = time;
      finished++;
    }
  }

  int total = 0;
  for (int j = 0; j < n; j++) {
    total += completion[j] - jobs[j].arrival;
  }
  t.set("average turnaround", static_cast<double>(total) / n);
  return completion;
}

void run(const Json& input, Tracer& t) {
  int quantum = static_cast<int>(input["quantum"].as_int());
  t.set("quantum", quantum);
  std::vector<Job> jobs;
  for (const Json& job : input["jobs"].as_array()) {
    jobs.push_back({static_cast<int>(job[0].as_int()), static_cast<int>(job[1].as_int())});
  }
  round_robin(jobs, quantum, t);
}

ALGOVIZ_TOPIC("systems/round-robin-scheduling", run)

}  // namespace

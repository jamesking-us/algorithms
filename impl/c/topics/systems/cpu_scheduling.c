// CPU scheduling: first come first served, shortest job first and shortest remaining time
// first, run on the same jobs and drawn as one Gantt chart.
#include "algoviz/topic.h"

typedef struct {
  int arrival;
  int burst;
} Job;

static const char *const POLICIES[] = {"FCFS", "SJF", "SRTF"};
enum { POLICY_COUNT = 3 };

static int by_arrival(const void *a, const void *b) {
  const Job *x = a;
  const Job *y = b;
  if (x->arrival != y->arrival) return x->arrival < y->arrival ? -1 : 1;
  return x->burst < y->burst ? -1 : (x->burst > y->burst ? 1 : 0);
}

// When the last job finishes. None of the three policies idles while a job is waiting,
// so it is the same for all of them.
static int finish_time(const Job *jobs, int n) {
  Job *sorted = AV_NEW(Job, n > 0 ? n : 1);
  for (int j = 0; j < n; j++) sorted[j] = jobs[j];
  av_sort(sorted, n, sizeof(Job), by_arrival);
  int time = 0;
  for (int j = 0; j < n; j++) {
    time = (time > sorted[j].arrival ? time : sorted[j].arrival) + sorted[j].burst;
  }
  return time;
}

// The key the ready queue is ordered by: what each policy means by "next".
static int priority(const char *policy, int arrival, int burst, int remaining) {
  if (strcmp(policy, "FCFS") == 0) return arrival;
  if (strcmp(policy, "SJF") == 0) return burst;
  return remaining;
}

// Run every job to completion under policy number `row`, one time unit at a time, writing
// the job that holds the CPU into that row of the Gantt chart and each job's times into that
// column of the two tables. Return each job's waiting time.
static int *schedule(const Job *jobs, int n, int row, AvGrid *gantt, AvGrid *waiting, AvGrid *turnarounds,
                     AvPriorityQueue *ready, AvTracer *t) {
  const char *policy = POLICIES[row];
  int *remaining = AV_NEW(int, n > 0 ? n : 1);
  for (int j = 0; j < n; j++) remaining[j] = jobs[j].burst;
  int *waits = AV_NEW(int, n > 0 ? n : 1);
  int time = 0;
  int running = -1;  // the job on the CPU, or -1
  int finished = 0;
  while (finished < n) {
    for (int j = 0; j < n; j++) {
      if (jobs[j].arrival == time) {  // job j arrives: it joins the ready queue
        av_priority_queue_push(ready, j + 1, priority(policy, jobs[j].arrival, jobs[j].burst, remaining[j]));
      }
    }
    // Only SRTF takes the CPU away from a running job, and only for strictly less work left.
    if (running >= 0 && strcmp(policy, "SRTF") == 0 && !av_priority_queue_empty(ready) &&
        av_priority_queue_min_priority(ready) < remaining[running]) {
      av_notef(t, "The front of the ready queue needs %d units, fewer than the %d P%d has left: preempt P%d",
               (int)av_priority_queue_min_priority(ready), remaining[running], running + 1, running + 1);
      av_priority_queue_push(ready, running + 1, remaining[running]);
      running = -1;
    }
    if (running < 0 && !av_priority_queue_empty(ready)) {
      running = av_priority_queue_pop(ready) - 1;
    }
    if (running < 0) {
      time++;  // nothing has arrived: the CPU idles
      continue;
    }

    av_grid_set(gantt, row, time, running + 1);
    av_grid_mark(gantt, row, time, "visited");
    remaining[running]--;
    time++;
    if (remaining[running] == 0) {
      int turnaround = time - jobs[running].arrival;
      waits[running] = turnaround - jobs[running].burst;  // time spent ready but not running
      av_grid_mark(gantt, row, time - 1, "done");
      av_grid_set(waiting, running, row, waits[running]);
      av_grid_set(turnarounds, running, row, turnaround);
      finished++;
      running = -1;
    }
  }
  int total = 0;
  for (int j = 0; j < n; j++) total += waits[j];
  av_set(t, av_format("%s average wait", policy), av_real((double)total / n));
  return waits;
}

// Schedule the jobs under each policy in turn. Return the waiting times, one list per policy.
static int **compare(const Job *jobs, int n, AvTracer *t) {
  const char **described = AV_NEW(const char *, n > 0 ? n : 1);
  const char **names = AV_NEW(const char *, n > 0 ? n : 1);
  for (int j = 0; j < n; j++) {
    described[j] = av_format("P%d arrives at %d, needs %d", j + 1, jobs[j].arrival, jobs[j].burst);
    names[j] = av_format("P%d", j + 1);
  }
  AvGrid *waiting = av_table(t, "waiting time", described, n, POLICIES, POLICY_COUNT);
  AvGrid *turnarounds = av_table(t, "turnaround time", names, n, POLICIES, POLICY_COUNT);
  const int end = finish_time(jobs, n);
  const char **times = AV_NEW(const char *, end > 0 ? end : 1);
  for (int time = 0; time < end; time++) times[time] = av_format("%d", time);
  AvGrid *gantt = av_table(t, "gantt", POLICIES, POLICY_COUNT, times, end);
  AvPriorityQueue *ready = av_priority_queue(t, "ready", NULL);

  int **waits = AV_NEW(int *, POLICY_COUNT);
  static const char *const explanations[] = {
      "First come, first served: the ready queue is ordered by arrival time",
      "Shortest job first: ordered by burst length, and a running job is never interrupted",
      "Shortest remaining time first: ordered by time left, and a newcomer with less left preempts",
  };
  for (int row = 0; row < POLICY_COUNT; row++) {
    av_note(t, explanations[row]);
    waits[row] = schedule(jobs, n, row, gantt, waiting, turnarounds, ready, t);
  }
  return waits;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *list = av_get(input, "jobs");
  const int n = av_len(list);
  Job *jobs = AV_NEW(Job, n > 0 ? n : 1);
  for (int j = 0; j < n; j++) {
    jobs[j] = (Job){(int)av_at_int(av_at(list, j), 0), (int)av_at_int(av_at(list, j), 1)};
  }
  compare(jobs, n, t);
}

ALGOVIZ_TOPIC("systems/cpu-scheduling", run);

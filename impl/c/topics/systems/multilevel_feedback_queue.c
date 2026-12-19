// Multilevel feedback queue: several ready queues, each with a longer quantum than the one above.
// A job that uses its whole quantum moves down a queue; one that stops early to wait for I/O
// stays where it is; every so often all jobs are boosted back to the top.
#include "algoviz/topic.h"

typedef struct {
  int arrival;
  int *bursts;  // CPU bursts, with a wait for I/O between each two
  int burst_count;
  int io;  // how long each wait for I/O lasts
} Job;

// Time enough for every job to finish: the CPU only idles before the last arrival or
// while some job waits for I/O.
static int horizon(const Job *jobs, int n) {
  int total = 0;
  for (int j = 0; j < n; j++) {
    if (total < jobs[j].arrival) total = jobs[j].arrival;
  }
  for (int j = 0; j < n; j++) {
    for (int b = 0; b < jobs[j].burst_count; b++) total += jobs[j].bursts[b];
    total += jobs[j].io * (jobs[j].burst_count - 1);
  }
  return total;
}

// Run every job to completion. Row j of the Gantt chart shows, in each time unit job j runs,
// the queue it was taken from. A boost every `boost` units (0 for never) lifts every job to
// queue 0. Return each job's completion time.
static int *mlfq(const Job *jobs, int n, const int *quanta, int levels, int boost, int columns, AvTracer *t) {
  const char **names = AV_NEW(const char *, n > 0 ? n : 1);
  for (int j = 0; j < n; j++) names[j] = av_format("P%d", j + 1);
  const char **times = AV_NEW(const char *, columns > 0 ? columns : 1);
  for (int time = 0; time < columns; time++) times[time] = av_format("%d", time);
  AvGrid *gantt = av_table(t, "gantt", names, n, times, columns);
  AvQueue **queues = AV_NEW(AvQueue *, levels);
  for (int k = 0; k < levels; k++) queues[k] = av_queue(t, av_format("queue %d", k), NULL);
  int *level = AV_NEW(int, n > 0 ? n : 1);  // the queue each job belongs to
  int *burst = AV_NEW(int, n > 0 ? n : 1);  // which of its CPU bursts each job is on
  int *left = AV_NEW(int, n > 0 ? n : 1);   // units left in the current burst
  for (int j = 0; j < n; j++) left[j] = jobs[j].bursts[0];
  int *wake = AV_NEW(int, n > 0 ? n : 1);  // when a job waiting for I/O becomes ready again, or -1
  for (int j = 0; j < n; j++) wake[j] = -1;
  int *completion = AV_NEW(int, n > 0 ? n : 1);
  int time = 0;
  int finished = 0;
  int running = -1;  // the job on the CPU, or -1
  int used = 0;      // units of its quantum the running job has used
  while (finished < n) {
    if (boost > 0 && time > 0 && time % boost == 0) {
      av_notef(t, "Time %d: priority boost, every job goes back to queue 0", time);
      for (int k = 1; k < levels; k++) {
        while (!av_queue_empty(queues[k])) {
          int lifted = av_queue_pop(queues[k]);
          av_queue_push(queues[0], lifted);
        }
      }
      for (int j = 0; j < n; j++) level[j] = 0;
      used = 0;
    }
    for (int j = 0; j < n; j++) {
      if (jobs[j].arrival == time || wake[j] == time) {  // arrives, or its I/O is done
        wake[j] = -1;
        av_queue_push(queues[level[j]], j + 1);
      }
    }
    // A job in a higher queue takes the CPU at once; the running job keeps its queue.
    if (running >= 0) {
      for (int k = 0; k < level[running]; k++) {
        if (!av_queue_empty(queues[k])) {
          av_notef(t, "A job is waiting in queue %d, above P%d: preempt P%d", k, running + 1, running + 1);
          av_queue_push(queues[level[running]], running + 1);
          running = -1;
          break;
        }
      }
    }
    if (running < 0) {
      for (int k = 0; k < levels; k++) {
        if (!av_queue_empty(queues[k])) {
          running = av_queue_pop(queues[k]) - 1;
          used = 0;
          break;
        }
      }
    }
    if (running < 0) {
      time++;  // every job is waiting for I/O or has not arrived
      continue;
    }

    av_grid_set(gantt, running, time, level[running]);
    av_grid_mark(gantt, running, time, "visited");
    left[running]--;
    used++;
    time++;
    const Job *job = &jobs[running];
    if (left[running] == 0) {
      burst[running]++;
      if (burst[running] == job->burst_count) {
        av_grid_mark(gantt, running, time - 1, "done");
        completion[running] = time;
        finished++;
      } else {
        // It gives up the CPU to wait for I/O, so it stays in its queue.
        left[running] = job->bursts[burst[running]];
        wake[running] = time + job->io;
        if (burst[running] == 1) {
          av_notef(t, "P%d stops to wait for I/O, so it stays in queue %d", running + 1, level[running]);
        }
      }
      running = -1;
    } else if (used == quanta[level[running]]) {
      if (level[running] < levels - 1) {
        level[running]++;
        av_notef(t, "P%d used its whole quantum of %d: down to queue %d", running + 1, used, level[running]);
      }
      av_queue_push(queues[level[running]], running + 1);
      running = -1;
    }
  }
  return completion;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *list = av_get(input, "jobs");
  const int n = av_len(list);
  Job *jobs = AV_NEW(Job, n > 0 ? n : 1);
  for (int j = 0; j < n; j++) {
    const AvJson *job = av_at(list, j);
    jobs[j] = (Job){(int)av_get_int(job, "arrival"), av_as_ints(av_get(job, "bursts")),
                    av_len(av_get(job, "bursts")), (int)av_get_int(job, "io")};
  }
  const int *quanta = av_as_ints(av_get(input, "quanta"));
  const int levels = av_len(av_get(input, "quanta"));
  int boost = (int)av_get_int(input, "boost");
  const char *shown = "";
  for (int k = 0; k < levels; k++) shown = av_format("%s%s%d", shown, k > 0 ? " " : "", quanta[k]);
  av_set(t, "quanta", av_str(shown));
  if (boost > 0) {
    av_set(t, "boost every", av_int(boost));
  } else {
    av_set(t, "boost every", av_str("never"));
  }
  // A first run that records nothing finds how many time units the chart needs.
  AvTracer *silent = av_tracer_none();
  const int *finish = mlfq(jobs, n, quanta, levels, boost, horizon(jobs, n), silent);
  int end = finish[0];
  for (int j = 1; j < n; j++) {
    if (end < finish[j]) end = finish[j];
  }
  mlfq(jobs, n, quanta, levels, boost, end, t);
}

ALGOVIZ_TOPIC("systems/multilevel-feedback-queue", run);

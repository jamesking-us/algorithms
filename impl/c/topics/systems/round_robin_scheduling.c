// Round-robin scheduling: each ready job in turn gets the CPU for at most one quantum, then
// goes to the back of the queue.
#include "algoviz/topic.h"

typedef struct {
  int arrival;
  int burst;
} Job;

static int by_arrival(const void *a, const void *b) {
  const Job *x = a;
  const Job *y = b;
  if (x->arrival != y->arrival) return x->arrival < y->arrival ? -1 : 1;
  return x->burst < y->burst ? -1 : (x->burst > y->burst ? 1 : 0);
}

// When the last job finishes: the CPU idles only while no job has arrived.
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

// Jobs that arrive at this time join the back of the ready queue, in input order.
static void admit(const Job *jobs, int n, int time, AvQueue *ready) {
  for (int j = 0; j < n; j++) {
    if (jobs[j].arrival == time) {
      av_queue_push(ready, j + 1);
    }
  }
}

// Run every job to completion. Row j of the Gantt chart shows, in each time unit job j runs,
// how much work it has left. Return each job's completion time.
static int *round_robin(const Job *jobs, int n, int quantum, AvTracer *t) {
  const char **names = AV_NEW(const char *, n > 0 ? n : 1);
  for (int j = 0; j < n; j++) names[j] = av_format("P%d", j + 1);
  const int end = finish_time(jobs, n);
  const char **times = AV_NEW(const char *, end > 0 ? end : 1);
  for (int time = 0; time < end; time++) times[time] = av_format("%d", time);
  AvGrid *gantt = av_table(t, "gantt", names, n, times, end);
  AvQueue *ready = av_queue(t, "ready", NULL);
  int *remaining = AV_NEW(int, n > 0 ? n : 1);
  for (int j = 0; j < n; j++) remaining[j] = jobs[j].burst;
  int *completion = AV_NEW(int, n > 0 ? n : 1);
  int time = 0;
  int finished = 0;
  int last = -1;  // the job that ran most recently
  int switches = 0;
  av_set(t, "context switches", av_int(switches));
  admit(jobs, n, time, ready);
  while (finished < n) {
    if (av_queue_empty(ready)) {
      time++;  // nothing is ready: the CPU idles
      admit(jobs, n, time, ready);
      continue;
    }
    int job = av_queue_pop(ready) - 1;
    if (last >= 0 && last != job) {
      switches++;  // save one job's registers, load another's
      av_set(t, "context switches", av_int(switches));
    }
    last = job;

    int slice = quantum < remaining[job] ? quantum : remaining[job];
    for (int unit = 0; unit < slice; unit++) {
      remaining[job]--;
      av_grid_set(gantt, job, time, remaining[job]);
      av_grid_mark(gantt, job, time, "visited");
      time++;
      admit(jobs, n, time, ready);  // a job arriving now queues ahead of the one being preempted
    }

    if (remaining[job] > 0) {
      av_queue_push(ready, job + 1);  // the quantum is used up: back of the queue
    } else {
      av_grid_mark(gantt, job, time - 1, "done");
      completion[job] = time;
      finished++;
    }
  }

  int total = 0;
  for (int j = 0; j < n; j++) {
    total += completion[j] - jobs[j].arrival;
  }
  av_set(t, "average turnaround", av_real((double)total / n));
  return completion;
}

static void run(const AvJson *input, AvTracer *t) {
  int quantum = (int)av_get_int(input, "quantum");
  av_set(t, "quantum", av_int(quantum));
  const AvJson *list = av_get(input, "jobs");
  const int n = av_len(list);
  Job *jobs = AV_NEW(Job, n > 0 ? n : 1);
  for (int j = 0; j < n; j++) {
    jobs[j] = (Job){(int)av_at_int(av_at(list, j), 0), (int)av_at_int(av_at(list, j), 1)};
  }
  round_robin(jobs, n, quantum, t);
}

ALGOVIZ_TOPIC("systems/round-robin-scheduling", run);

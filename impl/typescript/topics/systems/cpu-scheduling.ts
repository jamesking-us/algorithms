// CPU scheduling: first come first served, shortest job first and shortest remaining time
// first, run on the same jobs and drawn as one Gantt chart.
import type { TracedGrid, TracedPriorityQueue, Tracer } from '#algoviz';

const POLICIES = ['FCFS', 'SJF', 'SRTF'];

/** A job: when it arrives and how many time units it needs. */
type Job = [number, number];

/** When the last job finishes. None of the three policies idles while a job is waiting,
 * so it is the same for all of them. */
function finishTime(jobs: Job[]): number {
  let time = 0;
  const sorted = [...jobs].sort((a, b) => a[0] - b[0] || a[1] - b[1]);
  for (const [arrival, burst] of sorted) {
    time = Math.max(time, arrival) + burst;
  }
  return time;
}

/** The key the ready queue is ordered by: what each policy means by "next". */
function priority(policy: string, arrival: number, burst: number, remaining: number): number {
  if (policy === 'FCFS') {
    return arrival;
  }
  if (policy === 'SJF') {
    return burst;
  }
  return remaining;
}

/** Run every job to completion under policy number `row`, one time unit at a time, writing
 * the job that holds the CPU into that row of the Gantt chart and each job's times into that
 * column of the two tables. Return each job's waiting time. */
function schedule(
  jobs: Job[],
  row: number,
  gantt: TracedGrid,
  waiting: TracedGrid,
  turnarounds: TracedGrid,
  ready: TracedPriorityQueue<number>,
  t: Tracer,
): number[] {
  const policy = POLICIES[row];
  const n = jobs.length;
  const remaining = jobs.map(([, burst]) => burst);
  const waits = new Array<number>(n).fill(0);
  let time = 0;
  let running = -1; // the job on the CPU, or -1
  let finished = 0;
  while (finished < n) {
    for (let j = 0; j < n; j++) {
      if (jobs[j][0] === time) { // job j arrives: it joins the ready queue
        ready.push(j + 1, priority(policy, jobs[j][0], jobs[j][1], remaining[j]));
      }
    }
    // Only SRTF takes the CPU away from a running job, and only for strictly less work left.
    if (running >= 0 && policy === 'SRTF' && !ready.empty() && ready.minPriority() < remaining[running]) {
      t.note(`The front of the ready queue needs ${ready.minPriority()} units, fewer than the ${remaining[running]} P${running + 1} has left: preempt P${running + 1}`);
      ready.push(running + 1, remaining[running]);
      running = -1;
    }
    if (running < 0 && !ready.empty()) {
      running = ready.pop() - 1;
    }
    if (running < 0) {
      time += 1; // nothing has arrived: the CPU idles
      continue;
    }

    gantt.set(row, time, running + 1);
    gantt.mark(row, time, 'visited');
    remaining[running] -= 1;
    time += 1;
    if (remaining[running] === 0) {
      const [arrival, burst] = jobs[running];
      const turnaround = time - arrival;
      waits[running] = turnaround - burst; // time spent ready but not running
      gantt.mark(row, time - 1, 'done');
      waiting.set(running, row, waits[running]);
      turnarounds.set(running, row, turnaround);
      finished += 1;
      running = -1;
    }
  }
  let total = 0;
  for (const wait of waits) {
    total += wait;
  }
  t.set(`${policy} average wait`, total / n);
  return waits;
}

/** Schedule the jobs under each policy in turn. Return the waiting times, one list per policy. */
function compare(jobs: Job[], t: Tracer): number[][] {
  const waiting = t.table(
    'waiting time',
    jobs.map((job, j) => `P${j + 1} arrives at ${job[0]}, needs ${job[1]}`),
    POLICIES,
  );
  const turnarounds = t.table(
    'turnaround time',
    jobs.map((_, j) => `P${j + 1}`),
    POLICIES,
  );
  const times: string[] = [];
  const end = finishTime(jobs);
  for (let time = 0; time < end; time++) {
    times.push(String(time));
  }
  const gantt = t.table('gantt', POLICIES, times);
  const ready = t.priorityQueue('ready');

  const waits: number[][] = [];
  const explanations = [
    'First come, first served: the ready queue is ordered by arrival time',
    'Shortest job first: ordered by burst length, and a running job is never interrupted',
    'Shortest remaining time first: ordered by time left, and a newcomer with less left preempts',
  ];
  for (let row = 0; row < POLICIES.length; row++) {
    t.note(explanations[row]);
    waits.push(schedule(jobs, row, gantt, waiting, turnarounds, ready, t));
  }
  return waits;
}

interface Input {
  jobs: Job[];
}

export function run(input: Input, t: Tracer): void {
  compare(
    input.jobs.map(([arrival, burst]): Job => [arrival, burst]),
    t,
  );
}

// Multilevel feedback queue: several ready queues, each with a longer quantum than the one above.
// A job that uses its whole quantum moves down a queue; one that stops early to wait for I/O
// stays where it is; every so often all jobs are boosted back to the top.
import { Tracer } from '#algoviz';

interface Job {
  arrival: number;
  bursts: number[];
  io: number;
}

/** Time enough for every job to finish: the CPU only idles before the last arrival or
 * while some job waits for I/O. */
function horizon(jobs: Job[]): number {
  let total = 0;
  for (const job of jobs) {
    total = Math.max(total, job.arrival);
  }
  for (const job of jobs) {
    let work = 0;
    for (const burst of job.bursts) {
      work += burst;
    }
    total += work + job.io * (job.bursts.length - 1);
  }
  return total;
}

/** Run every job to completion. Row j of the Gantt chart shows, in each time unit job j runs,
 * the queue it was taken from. A boost every `boost` units (0 for never) lifts every job to
 * queue 0. Return each job's completion time. */
function mlfq(jobs: Job[], quanta: number[], boost: number, columns: number, t: Tracer): number[] {
  const n = jobs.length;
  const levels = quanta.length;
  const times: string[] = [];
  for (let time = 0; time < columns; time++) {
    times.push(String(time));
  }
  const gantt = t.table(
    'gantt',
    jobs.map((_, j) => `P${j + 1}`),
    times,
  );
  const queues = quanta.map((_, k) => t.queue(`queue ${k}`));
  const level = new Array<number>(n).fill(0); // the queue each job belongs to
  const burst = new Array<number>(n).fill(0); // which of its CPU bursts each job is on
  const left = jobs.map((job) => job.bursts[0]); // units left in the current burst
  const wake = new Array<number>(n).fill(-1); // when a job waiting for I/O becomes ready again, or -1
  const completion = new Array<number>(n).fill(0);
  let time = 0;
  let finished = 0;
  let running = -1; // the job on the CPU, or -1
  let used = 0; // units of its quantum the running job has used
  while (finished < n) {
    if (boost > 0 && time > 0 && time % boost === 0) {
      t.note(`Time ${time}: priority boost, every job goes back to queue 0`);
      for (let k = 1; k < levels; k++) {
        while (!queues[k].empty()) {
          const lifted = queues[k].pop();
          queues[0].push(lifted);
        }
      }
      level.fill(0);
      used = 0;
    }
    for (let j = 0; j < n; j++) {
      if (jobs[j].arrival === time || wake[j] === time) { // arrives, or its I/O is done
        wake[j] = -1;
        queues[level[j]].push(j + 1);
      }
    }
    // A job in a higher queue takes the CPU at once; the running job keeps its queue.
    if (running >= 0) {
      for (let k = 0; k < level[running]; k++) {
        if (!queues[k].empty()) {
          t.note(`A job is waiting in queue ${k}, above P${running + 1}: preempt P${running + 1}`);
          queues[level[running]].push(running + 1);
          running = -1;
          break;
        }
      }
    }
    if (running < 0) {
      for (let k = 0; k < levels; k++) {
        if (!queues[k].empty()) {
          running = queues[k].pop() - 1;
          used = 0;
          break;
        }
      }
    }
    if (running < 0) {
      time += 1; // every job is waiting for I/O or has not arrived
      continue;
    }

    gantt.set(running, time, level[running]);
    gantt.mark(running, time, 'visited');
    left[running] -= 1;
    used += 1;
    time += 1;
    const job = jobs[running];
    if (left[running] === 0) {
      burst[running] += 1;
      if (burst[running] === job.bursts.length) {
        gantt.mark(running, time - 1, 'done');
        completion[running] = time;
        finished += 1;
      } else {
        // It gives up the CPU to wait for I/O, so it stays in its queue.
        left[running] = job.bursts[burst[running]];
        wake[running] = time + job.io;
        if (burst[running] === 1) {
          t.note(`P${running + 1} stops to wait for I/O, so it stays in queue ${level[running]}`);
        }
      }
      running = -1;
    } else if (used === quanta[level[running]]) {
      if (level[running] < levels - 1) {
        level[running] += 1;
        t.note(`P${running + 1} used its whole quantum of ${used}: down to queue ${level[running]}`);
      }
      queues[level[running]].push(running + 1);
      running = -1;
    }
  }
  return completion;
}

interface Input {
  jobs: Job[];
  quanta: number[];
  boost: number;
}

export function run(input: Input, t: Tracer): void {
  const jobs = input.jobs;
  const quanta = input.quanta;
  const boost = input.boost;
  t.set('quanta', quanta.map((q) => String(q)).join(' '));
  if (boost > 0) {
    t.set('boost every', boost);
  } else {
    t.set('boost every', 'never');
  }
  // A first run that records nothing finds how many time units the chart needs.
  const end = Math.max(...mlfq(jobs, quanta, boost, horizon(jobs), Tracer.none()));
  mlfq(jobs, quanta, boost, end, t);
}

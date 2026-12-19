// Round-robin scheduling: each ready job in turn gets the CPU for at most one quantum, then
// goes to the back of the queue.
import type { TracedQueue, Tracer } from '#algoviz';

/** A job: when it arrives and how many time units it needs. */
type Job = [number, number];

/** When the last job finishes: the CPU idles only while no job has arrived. */
function finishTime(jobs: Job[]): number {
  let time = 0;
  const sorted = [...jobs].sort((a, b) => a[0] - b[0] || a[1] - b[1]);
  for (const [arrival, burst] of sorted) {
    time = Math.max(time, arrival) + burst;
  }
  return time;
}

/** Jobs that arrive at this time join the back of the ready queue, in input order. */
function admit(jobs: Job[], time: number, ready: TracedQueue<number>): void {
  for (let j = 0; j < jobs.length; j++) {
    if (jobs[j][0] === time) {
      ready.push(j + 1);
    }
  }
}

/** Run every job to completion. Row j of the Gantt chart shows, in each time unit job j runs,
 * how much work it has left. Return each job's completion time and the number of context switches. */
function roundRobin(jobs: Job[], quantum: number, t: Tracer): [number[], number] {
  const n = jobs.length;
  const times: string[] = [];
  const end = finishTime(jobs);
  for (let time = 0; time < end; time++) {
    times.push(String(time));
  }
  const gantt = t.table(
    'gantt',
    jobs.map((_, j) => `P${j + 1}`),
    times,
  );
  const ready = t.queue('ready');
  const remaining = jobs.map(([, burst]) => burst);
  const completion = new Array<number>(n).fill(0);
  let time = 0;
  let finished = 0;
  let last = -1; // the job that ran most recently
  let switches = 0;
  t.set('context switches', switches);
  admit(jobs, time, ready);
  while (finished < n) {
    if (ready.empty()) {
      time += 1; // nothing is ready: the CPU idles
      admit(jobs, time, ready);
      continue;
    }
    const job = ready.pop() - 1;
    if (last >= 0 && last !== job) {
      switches += 1; // save one job's registers, load another's
      t.set('context switches', switches);
    }
    last = job;

    const slice = Math.min(quantum, remaining[job]);
    for (let k = 0; k < slice; k++) {
      remaining[job] -= 1;
      gantt.set(job, time, remaining[job]);
      gantt.mark(job, time, 'visited');
      time += 1;
      admit(jobs, time, ready); // a job arriving now queues ahead of the one being preempted
    }

    if (remaining[job] > 0) {
      ready.push(job + 1); // the quantum is used up: back of the queue
    } else {
      gantt.mark(job, time - 1, 'done');
      completion[job] = time;
      finished += 1;
    }
  }

  let total = 0;
  for (let j = 0; j < n; j++) {
    total += completion[j] - jobs[j][0];
  }
  t.set('average turnaround', total / n);
  return [completion, switches];
}

interface Input {
  quantum: number;
  jobs: Job[];
}

export function run(input: Input, t: Tracer): void {
  t.set('quantum', input.quantum);
  roundRobin(
    input.jobs.map(([arrival, burst]): Job => [arrival, burst]),
    input.quantum,
    t,
  );
}

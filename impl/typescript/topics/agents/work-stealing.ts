// Work stealing: every worker has its own double-ended queue of tasks. A worker takes tasks from the
// front of its own queue, and puts the subtasks a task spawns there too. A worker with nothing to do picks
// another worker at random and steals the task at the back of that worker's queue. The same workload is
// then run with no stealing and with one queue shared by all, to compare the finish times. The tasks are
// stand-ins: each takes its given number of time units and may spawn further tasks when it ends.
import { Prng, Tracer, type TracedGrid } from '#algoviz';

/** A worker's queue as a row of the table. Slot 0 is the back, where thieves take; the owner pushes
 * and takes at the other end. Slots count from the right-hand side of the row, so the front of the
 * queue is its left-most task. */
class Deque {
  readonly table: TracedGrid;
  readonly row: number;
  readonly tasks: number[] = []; // back first
  back = 0; // the slot of tasks[0]
  widest = 0; // the most slots ever in use

  constructor(table: TracedGrid, row: number) {
    this.table = table;
    this.row = row;
  }

  empty(): boolean {
    return this.tasks.length === 0;
  }

  column(slot: number): number {
    return this.table.cols() - 1 - slot;
  }

  pushFront(task: number): void {
    if (this.tasks.length === 0) {
      this.back = 0; // an empty queue starts again at the edge
    }
    const slot = this.back + this.tasks.length;
    this.tasks.push(task);
    this.widest = Math.max(this.widest, slot + 1);
    this.table.set(this.row, this.column(slot), task + 1);
  }

  takeFront(): number {
    const task = this.tasks.pop()!;
    this.table.clear(this.row, this.column(this.back + this.tasks.length));
    return task;
  }

  stealBack(): number {
    this.table.get(this.row, this.column(this.back)); // the thief looks at the far end of the queue
    this.table.clear(this.row, this.column(this.back));
    this.back += 1;
    return this.tasks.shift()!;
  }
}

/** Run every task. `start` lists each worker's tasks, front first. mode is "steal", "none" (a worker
 * with an empty queue stays idle) or "shared" (one queue for all, served in order). Time moves in
 * units: in each, the idle workers look for work in turn, then every busy worker works one unit.
 * Return the finish time, the number of steals, and the most slots any queue needed. */
function simulate(
  queues: TracedGrid,
  timeline: TracedGrid,
  t: Tracer,
  durations: number[],
  spawns: number[][],
  start: number[][],
  mode: string,
  prng: Prng,
): [number, number, number] {
  const workers = start.length;
  const deques = start.map((_, w) => new Deque(queues, w));
  const shared: number[] = [];
  let left = 0; // tasks not finished yet
  for (let w = 0; w < workers; w++) {
    if (mode === 'shared') {
      shared.push(...start[w]);
    } else {
      for (const task of [...start[w]].reverse()) {
        // the first task of the list ends up at the front
        deques[w].pushFront(task);
      }
    }
    left += start[w].length;
  }
  const running = new Array<number>(workers).fill(-1);
  const remaining = new Array<number>(workers).fill(0);
  const stolen = new Array<boolean>(workers).fill(false);
  let steals = 0;
  let misses = 0; // attempts to steal from a worker whose queue was empty
  let time = 0;
  while (left > 0) {
    t.set('time', time);
    for (let w = 0; w < workers; w++) {
      if (running[w] >= 0) {
        continue;
      }
      let task = -1;
      stolen[w] = false;
      if (mode === 'shared') {
        if (shared.length > 0) {
          task = shared.shift()!;
        }
      } else if (!deques[w].empty()) {
        task = deques[w].takeFront();
      } else if (mode === 'steal' && workers > 1) {
        let victim = prng.nextInt(workers - 1); // any worker but itself
        if (victim >= w) {
          victim += 1;
        }
        if (!deques[victim].empty()) {
          task = deques[victim].stealBack();
          stolen[w] = true;
          steals += 1;
          t.set('steals', steals);
        } else {
          misses += 1;
          t.set('failed steal attempts', misses);
        }
      }
      if (task >= 0) {
        running[w] = task;
        remaining[w] = durations[task];
      }
    }
    for (let w = 0; w < workers; w++) {
      const task = running[w];
      if (task < 0) {
        continue;
      }
      timeline.set(w, time, task + 1);
      timeline.mark(w, time, stolen[w] ? 'frontier' : 'done');
      remaining[w] -= 1;
      if (remaining[w] > 0) {
        continue;
      }
      running[w] = -1;
      left -= 1;
      for (const child of spawns[task]) {
        // subtasks go to the front of the queue of the worker that made them
        left += 1;
        if (mode === 'shared') {
          shared.push(child);
        } else {
          deques[w].pushFront(child);
        }
      }
    }
    time += 1;
  }
  let widest = 0;
  for (const deque of deques) {
    widest = Math.max(widest, deque.widest);
  }
  return [time, steals, widest];
}

interface Input {
  durations: number[];
  spawns: number[][];
  queues: number[][];
  seed: number;
}

/** The same simulation with nothing drawn, in tables large enough for any run: a queue never holds
 * more than every task, and some worker is busy in every time unit. */
function dryRun(input: Input, mode: string): [number, number, number] {
  const quiet = Tracer.none();
  const durations = input.durations;
  const workers = input.queues.map(() => '');
  let total = 0;
  for (const duration of durations) {
    total += duration;
  }
  return simulate(
    quiet.table('queues', workers, durations.map(() => '')),
    quiet.table('timeline', workers, new Array<string>(total).fill('')),
    quiet,
    durations,
    input.spawns,
    input.queues,
    mode,
    new Prng(input.seed),
  );
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Own task');
  t.legend('frontier', 'Stolen task');
  t.legend('path', 'This run');
  const workers = input.queues.length;
  const [length, , widest] = dryRun(input, 'steal'); // how large the two tables must be
  const queues = t.table(
    'queues',
    Array.from({ length: workers }, (_, w) => `queue ${w + 1}`),
    new Array<string>(widest).fill(''),
  );
  const timeline = t.table(
    'timeline',
    Array.from({ length: workers }, (_, w) => `worker ${w + 1}`),
    Array.from({ length }, (_, s) => String(s)),
  );
  t.set('steals', 0);
  t.set('failed steal attempts', 0);
  const [finish, steals] = simulate(
    queues,
    timeline,
    t,
    input.durations,
    input.spawns,
    input.queues,
    'steal',
    new Prng(input.seed),
  );
  const compare = t.table('finish time', ['work stealing', 'no stealing', 'one shared queue'], ['time']);
  compare.set(0, 0, finish);
  compare.mark(0, 0, 'path');
  const [alone] = dryRun(input, 'none');
  compare.set(1, 0, alone);
  const [together] = dryRun(input, 'shared');
  compare.set(2, 0, together);
  t.note(
    `With ${steals} ${steals === 1 ? 'steal' : 'steals'} the work is done at time ${finish}. Without ` +
      `stealing it takes ${alone}; one shared queue takes ${together}, but every take from it is a point ` +
      'where the workers contend',
  );
}

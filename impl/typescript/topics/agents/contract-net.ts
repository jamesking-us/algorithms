// Contract-net task allocation: a manager announces each task to every worker agent, the workers that
// can do it bid the time at which they would finish it, and the manager awards the task to the earliest
// bid. A worker that already holds as many tasks as it will take declines. The schedule is then compared
// with two allocations that use no bids: dealing the tasks round robin, and dealing them round robin
// while idle workers steal queued tasks from busy ones.
//
// No language model runs here: each worker's estimate is a scripted cost per unit of work, which may
// differ from what the work really costs it.
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

const MANAGER = 0; // node 0 of the graph; worker w is node w + 1

type Task = [number, number]; // kind, size

class Worker {
  name: string;
  cost: number[]; // ticks per unit of each kind of task; 0 means it lacks the skill
  claims: number[]; // what it believes those costs are, and bids with

  constructor(name: string, cost: number[], claims: number[]) {
    this.name = name;
    this.cost = cost;
    this.claims = claims;
  }

  can(kind: number): boolean {
    return this.cost[kind] > 0;
  }
}

/** When a worker believes it will finish its queue. */
function promisedFinish(worker: Worker, tasks: Task[], queue: number[]): number {
  let total = 0;
  for (const i of queue) {
    total += tasks[i][1] * worker.claims[tasks[i][0]];
  }
  return total;
}

/** Deal the tasks in turn to the next worker that has the skill. Return each worker's queue. */
function roundRobin(workers: Worker[], tasks: Task[]): number[][] {
  const queues: number[][] = workers.map(() => []);
  let turn = 0;
  for (const [i, [kind]] of tasks.entries()) {
    while (!workers[turn % workers.length].can(kind)) {
      turn += 1;
    }
    queues[turn % workers.length].push(i);
    turn += 1;
  }
  return queues;
}

/** When each worker finishes its queue, at its real costs. */
function finishTimes(workers: Worker[], tasks: Task[], queues: number[][]): number[] {
  const times: number[] = [];
  for (let w = 0; w < workers.length; w++) {
    let total = 0;
    for (const i of queues[w]) {
      total += tasks[i][1] * workers[w].cost[tasks[i][0]];
    }
    times.push(total);
  }
  return times;
}

/** Deal round robin, then let a worker whose queue is empty take the last task from the longest
 * queue it has the skill for. Return when the last task finishes. */
function workStealing(workers: Worker[], tasks: Task[]): number {
  const queues = roundRobin(workers, tasks);
  const freeAt = new Array<number>(workers.length).fill(0);
  const retired = new Array<boolean>(workers.length).fill(false);
  while (!retired.every((r) => r)) {
    let w = -1;
    for (let v = 0; v < workers.length; v++) {
      if (!retired[v] && (w < 0 || freeAt[v] < freeAt[w])) {
        w = v;
      }
    }
    let task: number;
    if (queues[w].length > 0) {
      task = queues[w].shift()!;
    } else {
      let victim = -1;
      for (let v = 0; v < workers.length; v++) {
        if (queues[v].length > 0 && workers[w].can(tasks[queues[v][queues[v].length - 1]][0])
          && (victim < 0 || queues[v].length > queues[victim].length)) {
          victim = v;
        }
      }
      if (victim < 0) {
        retired[w] = true; // nothing left that it can do
        continue;
      }
      task = queues[victim].pop()!;
    }
    freeAt[w] += tasks[task][1] * workers[w].cost[tasks[task][0]];
  }
  return Math.max(...freeAt);
}

/** Announce every task in order and award it to the earliest bid. Return each worker's tasks and
 * the number of messages sent. */
function contractNet(g: TracedGraph, bids: TracedGrid, workers: Worker[], tasks: Task[],
  names: string[], capacity: number, t: Tracer): [number[][], number] {
  const queues: number[][] = workers.map(() => []);
  const promised = new Array<number>(workers.length).fill(0); // when each worker believes it will be done with what it has won
  let messages = 0;
  for (const [i, [kind, size]] of tasks.entries()) {
    t.set('announced', names[i]);
    g.markNode(MANAGER, 'active');
    messages += workers.length;
    let best = -1;
    let bestBid = 0;
    for (const [w, worker] of workers.entries()) {
      if (!worker.can(kind)) {
        bids.setText(i, w, '-');
        continue;
      }
      if (queues[w].length >= capacity) {
        bids.setText(i, w, 'busy');
        g.labelEdge(MANAGER, w + 1, 'busy');
        messages += 1;
        continue;
      }
      const bid = promised[w] + size * worker.claims[kind];
      bids.set(i, w, bid);
      g.labelEdge(MANAGER, w + 1, `bid ${bid}`);
      messages += 1;
      if (best < 0 || bid < bestBid) {
        best = w;
        bestBid = bid;
      }
    }
    if (best < 0) { // every worker that could do it is full: give it to the one that will be free first
      for (const [w, worker] of workers.entries()) {
        if (worker.can(kind) && (best < 0 || promised[w] < promised[best])) {
          best = w;
        }
      }
      bestBid = promised[best] + size * workers[best].claims[kind];
      t.note(`Every worker that can do ${names[i]} is busy: the manager waits for ${workers[best].name}, `
        + 'the first to free up');
      bids.set(i, best, bestBid);
    }
    bids.mark(i, best, 'done');
    g.labelEdge(MANAGER, best + 1, `award ${names[i]}`);
    messages += 1;
    queues[best].push(i);
    promised[best] = bestBid;
    g.setValue(best + 1, bestBid);
    t.set('messages', messages);
  }
  g.markNode(MANAGER, 'done');
  return [queues, messages];
}

/** Run the contract net, then compare it with round robin and work stealing. Return the three
 * finishing times of the last task, in that order. */
function allocate(g: TracedGraph, workers: Worker[], tasks: Task[], names: string[], capacity: number,
  t: Tracer): number[] {
  const bids = t.table('bids', names, workers.map((w) => w.name));
  const [queues, messages] = contractNet(g, bids, workers, tasks, names, capacity, t);
  const actual = finishTimes(workers, tasks, queues);
  for (let w = 0; w < workers.length; w++) {
    g.setValue(w + 1, actual[w]);
    const promised = promisedFinish(workers[w], tasks, queues[w]);
    if (actual[w] > promised) {
      g.markNode(w + 1, 'rejected');
      t.note(`${workers[w].name} promised to finish at ${promised} but takes until ${actual[w]}: its estimates `
        + 'were too low');
    }
  }
  const makespans = [Math.max(...actual), Math.max(...finishTimes(workers, tasks, roundRobin(workers, tasks))),
    workStealing(workers, tasks)];
  const chart = t.labelledArray('last task done', makespans, ['contract net', 'round robin', 'work stealing']);
  const best = Math.min(...makespans);
  for (let k = 0; k < 3; k++) {
    if (makespans[k] === best) {
      chart.mark(k, 'done');
    }
  }
  t.note(`Last task done at tick ${makespans[0]} with the contract net, ${makespans[1]} round robin, `
    + `${makespans[2]} with work stealing. The contract net sent ${messages} messages; dealing sends `
    + `${tasks.length}`);
  return makespans;
}

interface Input {
  kinds: string[];
  workers: { name: string; cost: number[]; claims?: number[] }[];
  tasks: { name: string; kind: string; size: number }[];
  graph: GraphSpec;
  capacity: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('active', 'Announcing');
  t.legend('done', 'Awarded');
  t.legend('rejected', 'Late');
  const kinds = input.kinds;
  const workers: Worker[] = [];
  for (const spec of input.workers) {
    workers.push(new Worker(spec.name, spec.cost, spec.claims ?? spec.cost));
  }
  const tasks: Task[] = input.tasks.map((task) => [kinds.indexOf(task.kind), task.size]);
  const names = input.tasks.map((task) => `${task.name} ${task.kind} ${task.size}`);
  const g = t.graph('agents', input.graph);
  allocate(g, workers, tasks, names, input.capacity, t);
}

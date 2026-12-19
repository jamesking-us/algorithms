// Task graph and shared task list: tasks with durations and dependencies, and a pool of agents that
// claim work from one shared list. A task goes on the list when everything it depends on is done; an
// idle agent takes the task at the head of the list; the clock jumps to the next finish. A task whose
// attempt fails goes back on the list. The agents are stand-ins: a task simply takes its duration.
import { Tracer, type GraphSpec, type TracedGraph, type TracedGrid, type TracedQueue } from '#algoviz';

const STATE = 0; // the columns of the board
const AGENT = 1;
const START = 2;
const END = 3;
const TRIES = 4;

/** Run every task of the graph with `agents` agents. An edge u -> v says v depends on u; the graph
 * has no cycle. failures[u] is how many attempts at task u fail before one succeeds. Return the
 * finish time, and for every task the start of its successful attempt and its end. */
function schedule(
  g: TracedGraph,
  board: TracedGrid,
  ready: TracedQueue<number>,
  t: Tracer,
  durations: number[],
  agents: number,
  failures: number[],
): [number, number[], number[]] {
  const n = g.size();
  const waiting = new Array<number>(n).fill(0); // dependencies of each task that are not done yet
  for (const { v } of g.edges()) {
    waiting[v] += 1;
  }
  const left = [...failures]; // failures still to come
  const tries = new Array<number>(n).fill(0);
  const start = new Array<number>(n).fill(0);
  const end = new Array<number>(n).fill(0);
  const holds = new Array<number>(agents).fill(-1); // the task each agent is working on, -1 if it is idle
  const until = new Array<number>(agents).fill(0); // when that task's attempt ends
  let time = 0;
  t.set('time', time);
  for (let u = 0; u < n; u++) {
    if (waiting[u] === 0) {
      post(g, board, ready, u);
    } else {
      board.setText(u, STATE, 'wait');
    }
  }
  let done = 0;
  while (done < n) {
    // Every idle agent claims the task at the head of the shared list.
    for (let a = 0; a < agents; a++) {
      if (holds[a] < 0 && !ready.empty()) {
        const u = ready.pop();
        holds[a] = u;
        until[a] = time + durations[u];
        tries[u] += 1;
        start[u] = time;
        g.markNode(u, 'active');
        board.setText(u, STATE, 'run');
        board.mark(u, STATE, 'active');
        board.set(u, AGENT, a + 1);
        board.set(u, START, time);
        board.set(u, TRIES, tries[u]);
      }
    }
    // Nothing changes until an attempt ends: the clock jumps to the earliest end.
    time = -1;
    for (let a = 0; a < agents; a++) {
      if (holds[a] >= 0 && (time < 0 || until[a] < time)) {
        time = until[a];
      }
    }
    t.set('time', time);
    for (let a = 0; a < agents; a++) {
      if (holds[a] < 0 || until[a] !== time) {
        continue;
      }
      const u = holds[a];
      holds[a] = -1;
      if (left[u] > 0) {
        // the attempt failed: back on the list for whoever is free
        left[u] -= 1;
        g.markNode(u, 'rejected');
        board.setText(u, STATE, 'fail');
        board.mark(u, STATE, 'rejected');
        t.note(`The attempt at ${g.label(u)} fails at time ${time}: the task goes back on the list`);
        ready.push(u);
        continue;
      }
      done += 1;
      end[u] = time;
      g.markNode(u, 'done');
      board.set(u, END, time);
      board.setText(u, STATE, 'done');
      board.mark(u, STATE, 'done');
      for (const v of g.neighbors(u)) {
        waiting[v] -= 1;
        if (waiting[v] === 0) {
          // its last dependency is done: no longer blocked
          post(g, board, ready, v);
        }
      }
    }
  }
  return [time, start, end];
}

/** Put a task that nothing blocks any more on the shared list. */
function post(g: TracedGraph, board: TracedGrid, ready: TracedQueue<number>, u: number): void {
  ready.push(u);
  g.markNode(u, 'frontier');
  board.setText(u, STATE, 'ready');
  board.mark(u, STATE, 'frontier');
}

/** The labels of every node of the graph. */
function labels(g: TracedGraph): string[] {
  const result: string[] = [];
  for (let u = 0; u < g.size(); u++) {
    result.push(g.label(u));
  }
  return result;
}

/** The finish time with a pool of the given size, worked out without drawing anything. */
function finishTime(input: Input, agents: number): number {
  const quiet = Tracer.none();
  const g = quiet.graph('tasks', input.graph);
  const board = quiet.table('board', labels(g), ['state', 'agent', 'start', 'end', 'tries']);
  return schedule(g, board, quiet.queue('task list'), quiet, input.durations, agents, input.failures)[0];
}

interface Input {
  graph: GraphSpec;
  durations: number[];
  failures: number[];
  agents: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'Ready');
  t.legend('active', 'Running');
  t.legend('done', 'Done');
  t.legend('rejected', 'Failed');
  t.legend('path', 'This run');
  const g = t.graph('tasks', input.graph);
  const n = g.size();
  const board = t.table('board', labels(g), ['state', 'agent', 'start', 'end', 'tries']);
  const ready = t.queue('task list', 'tasks');
  const agents = input.agents;
  schedule(g, board, ready, t, input.durations, agents, input.failures);
  // The same plan with pools of other sizes.
  const pool = t.table('pool', ['1 agent', '2 agents', '3 agents', 'no limit'], ['finish time']);
  for (let k = 1; k < 4; k++) {
    pool.set(k - 1, 0, finishTime(input, k));
    if (k === agents) {
      pool.mark(k - 1, 0, 'path');
    }
  }
  const shortest = finishTime(input, n); // an agent for every task: only the dependencies hold anything back
  pool.set(3, 0, shortest);
  t.note(
    `With an agent for every task the plan still takes ${shortest}: ` +
      'the chains of dependent tasks, not the size of the pool, set that floor',
  );
}

// Critical path method: earliest and latest start of every task in a project, and the chain of tasks that cannot slip.
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

// the rows of the table
const DURATION = 0;
const EARLY_START = 1;
const EARLY_FINISH = 2;
const LATE_START = 3;
const LATE_FINISH = 4;
const SLACK = 5;

/** Kahn's algorithm, untraced except for the order it produces. */
function topologicalOrder(g: TracedGraph, t: Tracer): number[] {
  const indegree = new Array<number>(g.size()).fill(0);
  const successors: number[][] = Array.from({ length: g.size() }, () => []);
  for (const { u, v } of g.edges()) {
    indegree[v] += 1;
    successors[u].push(v);
  }
  const order = t.list('order', 'g');
  const ready: number[] = [];
  for (let u = 0; u < g.size(); u++) {
    if (indegree[u] === 0) {
      ready.push(u);
    }
  }
  while (ready.length > 0) {
    const u = ready.shift()!;
    order.append(u);
    for (const v of successors[u]) {
      indegree[v] -= 1;
      if (indegree[v] === 0) {
        ready.push(v);
      }
    }
  }
  return order.toArray();
}

/**
 * Return the length of the project and the slack of every task.
 *
 * Node u is a task that takes duration[u]; an edge u -> v says that v cannot start before u finishes.
 * The graph must have no cycle.
 */
export function criticalPath(g: TracedGraph, schedule: TracedGrid, t: Tracer, duration: number[]): [number, number[]] {
  const n = g.size();
  for (let u = 0; u < n; u++) {
    schedule.set(DURATION, u, duration[u]);
    g.setValue(u, 0);
  }
  const order = topologicalOrder(g, t);

  // Forward pass: a task can start once the last of the tasks before it has finished.
  const earlyStart = new Array<number>(n).fill(0);
  const earlyFinish = new Array<number>(n).fill(0);
  for (const u of order) {
    g.markNode(u, 'active');
    schedule.set(EARLY_START, u, earlyStart[u]);
    earlyFinish[u] = earlyStart[u] + duration[u];
    schedule.set(EARLY_FINISH, u, earlyFinish[u]);
    for (const v of g.neighbors(u)) {
      if (earlyFinish[u] > earlyStart[v]) {
        earlyStart[v] = earlyFinish[u];
        g.setValue(v, earlyStart[v]);
      }
    }
    g.markNode(u, 'visited');
  }
  let length = 0;
  for (let u = 0; u < n; u++) {
    length = Math.max(length, earlyFinish[u]);
  }
  t.set('project length', length);

  // Backward pass: a task must finish before the first of the tasks after it has to start.
  t.note('Backward pass, from the end: the latest each task may finish without delaying the project');
  for (let u = 0; u < n; u++) {
    g.setValue(u, null);
  }
  const lateStart = new Array<number>(n).fill(0);
  const lateFinish = new Array<number>(n).fill(length);
  const slack = new Array<number>(n).fill(0);
  for (const u of [...order].reverse()) {
    g.markNode(u, 'active');
    for (const v of g.neighbors(u)) {
      if (lateStart[v] < lateFinish[u]) {
        lateFinish[u] = lateStart[v];
      }
    }
    schedule.set(LATE_FINISH, u, lateFinish[u]);
    lateStart[u] = lateFinish[u] - duration[u];
    schedule.set(LATE_START, u, lateStart[u]);
    slack[u] = lateStart[u] - earlyStart[u];
    schedule.set(SLACK, u, slack[u]);
    g.setValue(u, slack[u]);
    g.markNode(u, slack[u] === 0 ? 'path' : 'done');
  }

  // A dependency is critical when it joins two critical tasks with no gap between them.
  for (const { u, v } of g.edges()) {
    if (slack[u] === 0 && slack[v] === 0 && earlyFinish[u] === earlyStart[v]) {
      g.markEdge(u, v, 'path');
    }
  }
  return [length, slack];
}

export function run(input: { graph: GraphSpec; durations: number[] }, t: Tracer): void {
  t.legend('path', 'Critical');
  t.legend('done', 'Has slack');
  const g = t.graph('g', input.graph);
  const labels: string[] = [];
  for (let u = 0; u < g.size(); u++) {
    labels.push(g.label(u));
  }
  const schedule = t.table(
    'schedule',
    ['duration', 'earliest start', 'earliest finish', 'latest start', 'latest finish', 'slack'],
    labels,
  );
  criticalPath(g, schedule, t, input.durations);
}

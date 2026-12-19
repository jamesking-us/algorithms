// Girvan-Newman: find communities by removing, again and again, the edge that the most shortest paths cross.
import type { GraphSpec, TracedGraph, TracedPlot, Tracer } from '#algoviz';

/**
 * For every edge still present, the number of shortest paths between pairs of nodes that cross it.
 *
 * A pair joined by several shortest paths shares its one unit equally among them. This is Brandes'
 * method: one breadth-first search per source, then a pass back from the farthest nodes.
 */
function edgeBetweenness(n: number, ends: [number, number][], present: boolean[]): number[] {
  const adjacent: [number, number][][] = Array.from({ length: n }, () => []); // (neighbour, edge number)
  for (const [k, [u, v]] of ends.entries()) {
    if (present[k]) {
      adjacent[u].push([v, k]);
      adjacent[v].push([u, k]);
    }
  }
  const score = new Array<number>(ends.length).fill(0.0);
  for (let s = 0; s < n; s++) {
    const distance = new Array<number>(n).fill(-1);
    const paths = new Array<number>(n).fill(0);
    const before: [number, number][][] = Array.from({ length: n }, () => []);
    const order: number[] = [];
    distance[s] = 0;
    paths[s] = 1;
    const queue = [s];
    let head = 0;
    while (head < queue.length) {
      const v = queue[head];
      head += 1;
      order.push(v);
      for (const [w, k] of adjacent[v]) {
        if (distance[w] < 0) {
          distance[w] = distance[v] + 1;
          queue.push(w);
        }
        if (distance[w] === distance[v] + 1) {
          paths[w] += paths[v];
          before[w].push([v, k]);
        }
      }
    }
    const dependency = new Array<number>(n).fill(0.0);
    for (const w of order.reverse()) {
      for (const [v, k] of before[w]) {
        const share = (paths[v] / paths[w]) * (1.0 + dependency[w]);
        score[k] += share;
        dependency[v] += share;
      }
    }
  }
  for (let k = 0; k < ends.length; k++) {
    score[k] /= 2; // every pair was counted from both ends
  }
  return score;
}

/** Number the connected components 0, 1, 2, ... in order of their smallest node. */
function communities(n: number, ends: [number, number][], present: boolean[]): number[] {
  const adjacent: number[][] = Array.from({ length: n }, () => []);
  for (const [k, [u, v]] of ends.entries()) {
    if (present[k]) {
      adjacent[u].push(v);
      adjacent[v].push(u);
    }
  }
  const group = new Array<number>(n).fill(-1);
  let count = 0;
  for (let s = 0; s < n; s++) {
    if (group[s] !== -1) {
      continue;
    }
    group[s] = count;
    const queue = [s];
    let head = 0;
    while (head < queue.length) {
      const v = queue[head];
      head += 1;
      for (const w of adjacent[v]) {
        if (group[w] === -1) {
          group[w] = count;
          queue.push(w);
        }
      }
    }
    count += 1;
  }
  return group;
}

/**
 * How much more the communities hold of the original edges than random wiring with the same degrees would.
 *
 * Q = sum over communities c of L_c / m - (d_c / 2m)^2, where L_c counts the edges inside c and d_c adds up
 * the degrees of its nodes. Worked in whole numbers as (4m sum L_c - sum d_c^2) / 4m^2.
 */
function modularity(n: number, ends: [number, number][], group: number[]): number {
  const m = ends.length;
  if (m === 0) {
    return 0.0;
  }
  const inside = new Array<number>(n).fill(0);
  const degree = new Array<number>(n).fill(0);
  for (const [u, v] of ends) {
    degree[group[u]] += 1;
    degree[group[v]] += 1;
    if (group[u] === group[v]) {
      inside[group[u]] += 1;
    }
  }
  let numerator = 0;
  for (let c = 0; c < n; c++) {
    numerator += 4 * m * inside[c] - degree[c] * degree[c];
  }
  return numerator / (4 * m * m);
}

/** Write each node's community number beside it, where it changed. */
function show(g: TracedGraph, t: Tracer, shown: number[], group: number[]): void {
  for (let x = 0; x < g.size(); x++) {
    if (shown[x] !== group[x]) {
      shown[x] = group[x];
      g.setValue(x, group[x]);
    }
  }
  t.set('communities', Math.max(...group) + 1);
}

function sameGroups(a: number[], b: number[]): boolean {
  return a.length === b.length && a.every((x, i) => x === b[i]);
}

/** Remove every edge in turn and return the split into communities with the highest modularity, and that modularity. */
export function girvanNewman(g: TracedGraph, chart: TracedPlot, t: Tracer): [number[], number] {
  const n = g.size();
  const ends: [number, number][] = g.edges().map((e) => [e.u, e.v]);
  const present = new Array<boolean>(ends.length).fill(true);
  const shown = new Array<number>(n).fill(-1);
  let group = communities(n, ends, present);
  show(g, t, shown, group);
  let q = modularity(n, ends, group);
  t.set('modularity', q);
  chart.add('modularity', 0, q);
  let best = q;
  let bestGroup = [...group];

  for (let step = 1; step < ends.length + 1; step++) {
    const score = edgeBetweenness(n, ends, present);
    let cut = -1;
    for (let k = 0; k < ends.length; k++) {
      if (present[k]) {
        const [u, v] = ends[k];
        if (score[k] !== g.weight(u, v)) {
          g.setWeight(u, v, score[k]);
        }
        if (cut === -1 || score[k] > score[cut] + 1e-9) {
          cut = k; // the first edge with the highest score
        }
      }
    }
    const [u, v] = ends[cut];
    g.markEdge(u, v, 'active');
    present[cut] = false;
    g.markEdge(u, v, 'rejected');

    const split = communities(n, ends, present);
    if (!sameGroups(split, group)) {
      group = split;
      show(g, t, shown, group);
      q = modularity(n, ends, group);
      t.set('modularity', q);
      if (q > best + 1e-9) {
        best = q;
        bestGroup = [...group];
      }
    }
    chart.add('modularity', step, q);
  }

  t.note('The split with the highest modularity is the answer');
  show(g, t, shown, bestGroup);
  t.set('modularity', best);
  for (const [u, v] of ends) {
    g.markEdge(u, v, bestGroup[u] === bestGroup[v] ? 'done' : 'rejected');
  }
  return [bestGroup, best];
}

export function run(input: { graph: GraphSpec }, t: Tracer): void {
  t.legend('active', 'Most crossed');
  t.legend('rejected', 'Removed');
  t.legend('done', 'Inside a community');
  const g = t.graph('g', input.graph);
  const chart = t.plot('modularity', ['modularity'], 'edges removed', 'modularity');
  girvanNewman(g, chart, t);
}

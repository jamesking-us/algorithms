// Karger's randomised minimum cut: contract random edges until two groups of nodes remain, and keep the
// lightest cut found over many independent runs.
import { Prng, type Edge, type GraphSpec, type TracedGraph, type Tracer } from '#algoviz';

/** The total weight of the edges with one end on each side. */
function cutWeight(edges: Edge[], side: boolean[]): number {
  let total = 0;
  for (const { u, v, weight: w } of edges) {
    if (side[u] !== side[v]) {
      total += Math.trunc(w);
    }
  }
  return total;
}

/** The lightest cut, by trying every way to split the nodes in two (node 0 stays on the first side). */
function trueMinimum(g: TracedGraph): number {
  const n = g.size();
  let best = -1;
  for (let mask = 1; mask < 1 << (n - 1); mask++) {
    const side: boolean[] = [];
    for (let u = 0; u < n; u++) {
      side.push(u > 0 && ((mask >> (u - 1)) & 1) === 1);
    }
    const weight = cutWeight(g.edges(), side);
    if (best === -1 || weight < best) {
      best = weight;
    }
  }
  return best;
}

/** One run: while more than two groups remain, pick an edge between two groups at random, with probability
 * in proportion to its weight, and merge its groups. Returns the group of each node at the end. */
function contract(g: TracedGraph, prng: Prng, t: Tracer): number[] {
  const edges = g.edges();
  const n = g.size();
  const group: number[] = []; // every node starts as a group of its own
  for (let u = 0; u < n; u++) {
    group.push(u);
  }
  const inside = new Array<boolean>(edges.length).fill(false); // whether the edge now joins two nodes of one group
  let groups = n;
  while (groups > 2) {
    let total = 0;
    for (const { u, v, weight: w } of edges) {
      if (group[u] !== group[v]) {
        total += Math.trunc(w);
      }
    }
    if (total === 0) {
      break; // the graph is not connected: the groups left are already cut apart by nothing
    }
    let pick = prng.nextInt(total); // a point along the crossing edges laid end to end
    let chosen = -1;
    for (const [k, { u, v, weight: w }] of edges.entries()) {
      if (group[u] !== group[v]) {
        if (pick < Math.trunc(w)) {
          chosen = k;
          break;
        }
        pick -= Math.trunc(w);
      }
    }
    const { u, v } = edges[chosen];
    const keep = group[u];
    const gone = group[v];
    g.markEdge(u, v, 'tree');
    inside[chosen] = true;
    for (let x = 0; x < n; x++) {
      if (group[x] === gone) {
        group[x] = keep;
      }
    }
    groups -= 1;
    t.set('groups', groups);
    for (const [k, { u: a, v: b }] of edges.entries()) {
      if (!inside[k] && group[a] === group[b]) {
        inside[k] = true;
        g.markEdge(a, b, 'rejected'); // a loop on the merged group: it can never be cut
      }
    }
  }
  return group;
}

/** Colour the two groups and the edges between them. */
function showCut(g: TracedGraph, group: number[]): void {
  for (let u = 0; u < g.size(); u++) {
    g.markNode(u, group[u] === group[0] ? 'active' : 'done');
  }
  for (const { u, v } of g.edges()) {
    if (group[u] !== group[v]) {
      g.markEdge(u, v, 'target');
    }
  }
}

function clear(g: TracedGraph): void {
  for (let u = 0; u < g.size(); u++) {
    g.markNode(u, 'idle');
  }
  for (const { u, v } of g.edges()) {
    g.markEdge(u, v, 'idle');
  }
}

/** Return the lightest cut found in `runs` runs. The first `shown` runs are traced step by step. */
export function karger(g: TracedGraph, runs: number, shown: number, prng: Prng, t: Tracer): number {
  const n = g.size();
  const minimum = trueMinimum(g);
  const chart = t.plot('cuts', ['cut found', 'best so far'], 'run', 'cut weight', { steps: ['best so far'] });
  chart.reference('minimum cut', minimum);
  let best = -1;
  let bestGroup: number[] = [];
  let hits = 0;
  for (let run = 1; run < runs + 1; run++) {
    const quiet = run > shown;
    if (run === shown + 1) {
      t.note(`Skipping ahead: the other ${runs - shown} runs are shown only on the chart`);
    }
    if (quiet) {
      t.pause();
    }
    t.set('run', run);
    if (run > 1) {
      clear(g);
    }
    const group = contract(g, prng, t);
    const side = group.map((x) => x === group[0]);
    const cut = cutWeight(g.edges(), side);
    showCut(g, group);
    t.resume();
    if (!quiet) {
      t.note(`Run ${run}: two groups remain, and the edges between them weigh ${cut}`);
    }
    if (cut === minimum) {
      hits += 1;
    }
    if (best === -1 || cut < best) {
      best = cut;
      bestGroup = group;
    }
    chart.add('cut found', run, cut);
    chart.add('best so far', run, best);
  }
  if (runs > shown) {
    clear(g);
    showCut(g, bestGroup);
  }
  t.set('best cut', best);
  t.set('runs that found the minimum', hits);
  const pairs = Math.floor((n * (n - 1)) / 2);
  t.note(
    `${hits} of ${runs} runs found a cut of weight ${minimum}, the minimum. For ${n} nodes the theory promises ` +
      `at least 1 run in ${pairs}: ${pairs} runs all miss with probability below 1/e, and ${pairs} times ln n runs ` +
      'below 1/n',
  );
  return best;
}

export function run(input: { graph: GraphSpec; runs: number; shown: number; seed: number }, t: Tracer): void {
  t.legend('tree', 'Contracted');
  t.legend('rejected', 'Inside a group');
  t.legend('target', 'Cut edge');
  t.legend('active', 'Side of the first node');
  t.legend('done', 'Other side');
  const g = t.graph('g', input.graph);
  karger(g, input.runs, input.shown, new Prng(input.seed), t);
}

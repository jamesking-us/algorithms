// Spectral clustering: split a similarity graph in two by the signs of its Fiedler vector.
//
// Join every point to its k nearest neighbours. The graph Laplacian L = D - W (degrees on the diagonal, minus
// one for every edge) measures how much a labelling of the nodes changes across edges: x . L x is the sum of
// (x_i - x_j)^2 over the edges. The constant vector scores 0. The unit vector at right angles to it with the
// smallest score, the Fiedler vector, changes as little as possible along edges, so it is high on one tightly
// linked part of the graph and low on the other, and its signs cut the graph where few edges cross. Power
// iteration finds it: multiplying by c I - L, with c at least the largest eigenvalue of L, makes it the
// direction that grows fastest once the constant direction is taken out at every step.
import { Prng, type PlaneSpec, type TracedGraph, type TracedPlot, type Tracer } from '#algoviz';

type Pair = [number, number];

/** Edges (i, j), i < j, wherever j is among the k nearest points of i or i among those of j.
 *
 * Ties in distance go to the point that comes first. */
function nearestNeighbourEdges(points: Pair[], k: number): Pair[] {
  const n = points.length;
  const linked: boolean[][] = [];
  for (let i = 0; i < n; i++) {
    linked.push(new Array<boolean>(n).fill(false));
  }
  for (let i = 0; i < n; i++) {
    const order: Pair[] = [];
    for (let j = 0; j < n; j++) {
      if (j !== i) {
        const dx = points[i][0] - points[j][0];
        const dy = points[i][1] - points[j][1];
        order.push([dx * dx + dy * dy, j]);
      }
    }
    order.sort((a, b) => a[0] - b[0] || a[1] - b[1]);
    for (const [, j] of order.slice(0, k)) {
      linked[i][j] = true;
      linked[j][i] = true;
    }
  }
  const edges: Pair[] = [];
  for (let i = 0; i < n; i++) {
    for (let j = i + 1; j < n; j++) {
      if (linked[i][j]) {
        edges.push([i, j]);
      }
    }
  }
  return edges;
}

/** Take out the constant direction (subtract the mean) and scale to length 1. */
function deflateAndNormalise(v: number[]): void {
  let mean = 0.0;
  for (const x of v) {
    mean += x;
  }
  mean /= v.length;
  let length = 0.0;
  for (let i = 0; i < v.length; i++) {
    v[i] -= mean;
    length += v[i] * v[i];
  }
  length = Math.sqrt(length);
  if (length > 0.0) {
    for (let i = 0; i < v.length; i++) {
      v[i] /= length;
    }
  }
}

/** v . L v for a unit vector v: the sum of (v_i - v_j)^2 over the edges, the cut this labelling makes. */
function rayleigh(v: number[], edges: Pair[]): number {
  let total = 0.0;
  for (const [i, j] of edges) {
    const d = v[i] - v[j];
    total += d * d;
  }
  return total;
}

function show(graph: TracedGraph, chart: TracedPlot, t: Tracer, v: number[], edges: Pair[], iteration: number): void {
  t.set('iteration', iteration);
  for (let i = 0; i < v.length; i++) {
    graph.setValue(i, v[i]);
  }
  const estimate = rayleigh(v, edges);
  t.set('v . L v', estimate);
  chart.add('v . L v', iteration, estimate);
}

/** Power iteration with c I - L, keeping the vector at right angles to the constant vector.
 *
 * The first `shown` multiplications are shown, then one in `every`, and the last. */
function fiedlerVector(
  graph: TracedGraph,
  chart: TracedPlot,
  t: Tracer,
  seed: number,
  maxIterations: number,
  shown: number,
  every: number,
  tolerance: number,
): number[] {
  const n = graph.size();
  const edges = graph.edges().map((e): Pair => [e.u, e.v]);
  const neighbours: number[][] = [];
  for (let i = 0; i < n; i++) {
    neighbours.push([]);
  }
  for (const [u, v] of edges) {
    neighbours[u].push(v);
    neighbours[v].push(u);
  }
  let shift = 0.0; // c = twice the largest degree: no eigenvalue of L is larger
  for (let i = 0; i < n; i++) {
    shift = Math.max(shift, 2.0 * neighbours[i].length);
  }
  t.set('c', shift);
  const prng = new Prng(seed);
  let v = new Array<number>(n).fill(0.0);
  for (let i = 0; i < n; i++) {
    v[i] = 2.0 * prng.nextDouble() - 1.0;
  }
  deflateAndNormalise(v);
  show(graph, chart, t, v, edges, 0);
  let iteration = 0;
  while (iteration < maxIterations) {
    iteration += 1;
    const w = new Array<number>(n).fill(0.0);
    for (let i = 0; i < n; i++) {
      let total = (shift - neighbours[i].length) * v[i]; // (c I - L) v, one row at a time
      for (const j of neighbours[i]) {
        total += v[j];
      }
      w[i] = total;
    }
    deflateAndNormalise(w);
    let change = 0.0;
    for (let i = 0; i < n; i++) {
      change += (w[i] - v[i]) * (w[i] - v[i]);
    }
    v = w;
    const settled = change < tolerance * tolerance;
    if (iteration <= shown || iteration % every === 0 || settled || iteration === maxIterations) {
      show(graph, chart, t, v, edges, iteration);
    }
    if (settled) {
      break;
    }
    if (iteration === shown && shown < maxIterations) {
      t.note(`Skipping ahead: showing one multiplication in ${every}`);
    }
  }
  return v;
}

/** Cluster 1 where the Fiedler vector is at least 0, cluster 2 where it is negative; mark the edges cut. */
function split(graph: TracedGraph, t: Tracer, v: number[]): number[] {
  const side = v.map((x) => (x >= 0.0 ? 0 : 1));
  for (let i = 0; i < v.length; i++) {
    graph.markNode(i, side[i] === 0 ? 'visited' : 'done');
  }
  let cut = 0;
  for (const { u, v: w } of graph.edges()) {
    if (side[u] !== side[w]) {
      graph.markEdge(u, w, 'rejected');
      cut += 1;
    }
  }
  t.set('edges cut', cut);
  return side;
}

interface Input {
  plane: PlaneSpec;
  points: Pair[];
  k: number;
  seed: number;
  max_iterations: number;
  shown: number;
  every: number;
  tolerance: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('visited', 'Cluster 1');
  t.legend('done', 'Cluster 2');
  t.legend('rejected', 'Cut');
  const box = input.plane;
  const points = input.points;
  const edges = nearestNeighbourEdges(points, input.k);
  const width = box.x_max - box.x_min;
  const height = box.y_max - box.y_min;
  const nodes: { label: string; x: number; y: number }[] = [];
  for (const [i, [x, y]] of points.entries()) {
    nodes.push({ label: String.fromCharCode(65 + i), x: (x - box.x_min) / width, y: (box.y_max - y) / height });
  }
  const graph = t.graph('neighbours', { directed: false, nodes, edges: edges.map(([u, v]) => [u, v]) });
  const chart = t.plot('cut size', ['v . L v'], 'iteration', 'v . L v');
  const v = fiedlerVector(graph, chart, t, input.seed, input.max_iterations, input.shown, input.every, input.tolerance);
  split(graph, t, v);
}

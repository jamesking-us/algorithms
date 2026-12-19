// Three approximation algorithms with proven guarantees, each compared with the exact optimum found by brute
// force: vertex cover from a maximal matching (at most twice optimal), greedy set cover (within a factor
// H(largest set) of optimal) and Christofides' tour for metric travelling salesman (at most 1.5 times optimal).
import type { Edge, GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

/** The number to two decimal places without trailing zeros, written the same way in every language. */
function decimal(value: number): string {
  const hundredths = Math.floor(Math.abs(value) * 100.0 + 0.5);
  let text = String(Math.floor(hundredths / 100));
  if (hundredths % 100 !== 0) {
    text += '.' + String(Math.floor((hundredths % 100) / 10));
    if (hundredths % 10 !== 0) {
      text += String(hundredths % 10);
    }
  }
  return value < 0.0 && hundredths > 0 ? '-' + text : text;
}

function names(labels: string[]): string {
  return labels.join(', ');
}

function bitCount(mask: number): number {
  let count = 0;
  for (let m = mask; m > 0; m >>>= 1) {
    count += m & 1;
  }
  return count;
}

// -- Vertex cover ------------------------------------------------------------------------------------

/** Walk the edges; whenever neither end of an edge is covered yet, take both ends. Returns the cover. */
function matchingCover(g: TracedGraph, t: Tracer): number[] {
  const covered = new Array<boolean>(g.size()).fill(false);
  const cover: number[] = [];
  for (const { u, v } of g.edges()) {
    g.inspect(u, v);
    if (!covered[u] && !covered[v]) {
      covered[u] = true;
      covered[v] = true;
      cover.push(u, v);
      g.markEdge(u, v, 'path'); // no other taken edge shares an end with this one
      g.markNode(u, 'done');
      g.markNode(v, 'done');
      t.set('cover', cover.length);
    } else {
      g.markEdge(u, v, 'visited'); // already covered by an end taken earlier
    }
  }
  return cover;
}

/** The smallest set of nodes touching every edge, by trying every set in order of size. */
function smallestCover(n: number, edges: Edge[]): number[] {
  let best: number[] = [];
  for (let u = 0; u < n; u++) {
    best.push(u);
  }
  for (let mask = 0; mask < 1 << n; mask++) {
    if (bitCount(mask) < best.length && edges.every(({ u, v }) => ((mask >> u) & 1) !== 0 || ((mask >> v) & 1) !== 0)) {
      best = [];
      for (let u = 0; u < n; u++) {
        if (((mask >> u) & 1) !== 0) {
          best.push(u);
        }
      }
    }
  }
  return best;
}

function vertexCover(input: Input, t: Tracer): void {
  t.legend('path', 'Taken edge');
  t.legend('done', 'In the cover');
  t.legend('visited', 'Already covered');
  t.legend('target', 'In a smallest cover');
  const g = t.graph('g', input.graph!);
  t.note('Take any edge with neither end covered, and put both its ends in the cover');
  const cover = matchingCover(g, t);
  const taken = Math.floor(cover.length / 2);
  t.note(
    `The ${taken} taken edges share no ends, so any cover needs a different node for each of them: at least ` +
      `${taken} nodes. This cover has ${cover.length}, so it is at most twice the smallest`,
  );
  const best = smallestCover(g.size(), g.edges());
  for (const u of best) {
    g.markNode(u, 'target');
  }
  t.set('smallest cover', best.length);
  t.note(
    `Trying every set of nodes finds a smallest cover: ${names(best.map((u) => g.label(u)))}, ${best.length} nodes. ` +
      `The ratio is ${decimal(cover.length / best.length)}`,
  );
}

// -- Set cover ---------------------------------------------------------------------------------------

/** Repeatedly take the set that covers the most elements not yet covered. Returns the sets taken. */
function greedySetCover(table: TracedGrid, members: number[][], elements: number, t: Tracer): number[] {
  const count = members.length;
  const newCol = elements; // the column that counts each set's uncovered elements
  const covered = new Array<boolean>(elements).fill(false);
  const taken = new Array<boolean>(count).fill(false);
  const chosen: number[] = [];
  let remaining = elements;
  while (remaining > 0) {
    let best = -1;
    let bestGain = 0;
    for (let s = 0; s < count; s++) {
      if (taken[s]) {
        continue;
      }
      let gain = 0;
      for (const e of members[s]) {
        if (!covered[e]) {
          gain += 1;
        }
      }
      table.set(s, newCol, gain);
      if (gain > bestGain) {
        best = s;
        bestGain = gain;
      }
    }
    taken[best] = true;
    chosen.push(best);
    table.mark(best, newCol, 'target');
    for (const e of members[best]) {
      table.mark(best, e, 'path');
      if (!covered[e]) {
        covered[e] = true;
        remaining -= 1;
        for (let s = 0; s < count; s++) {
          if (s !== best && members[s].includes(e)) {
            table.mark(s, e, 'rejected'); // covered now: it no longer counts for this set
          }
        }
      }
    }
    t.set('sets taken', chosen.length);
    t.set('uncovered', remaining);
  }
  return chosen;
}

/** The fewest sets whose union is everything, by trying every choice of sets. */
function smallestSetCover(members: number[][], elements: number): number[] {
  const count = members.length;
  let best: number[] = [];
  for (let s = 0; s < count; s++) {
    best.push(s);
  }
  for (let mask = 0; mask < 1 << count; mask++) {
    if (bitCount(mask) >= best.length) {
      continue;
    }
    const covered = new Set<number>();
    for (let s = 0; s < count; s++) {
      if (((mask >> s) & 1) !== 0) {
        for (const e of members[s]) {
          covered.add(e);
        }
      }
    }
    if (covered.size === elements) {
      best = [];
      for (let s = 0; s < count; s++) {
        if (((mask >> s) & 1) !== 0) {
          best.push(s);
        }
      }
    }
  }
  return best;
}

function setCover(input: Input, t: Tracer): void {
  t.legend('target', 'Taken');
  t.legend('path', 'Covered by a taken set');
  t.legend('rejected', 'Already covered');
  const elements = input.elements!;
  const sets = input.sets!;
  const labels = sets.map((s) => s.name);
  const members = sets.map((s) => s.items.map((e) => e - 1));
  const columns: string[] = [];
  for (let e = 0; e < elements; e++) {
    columns.push(String(e + 1));
  }
  columns.push('new');
  const table = t.table('sets', labels, columns);
  for (let s = 0; s < sets.length; s++) {
    for (const e of members[s]) {
      table.set(s, e, 1);
    }
  }
  t.note('Each round, count the uncovered elements in every set and take the set with the most');
  const chosen = greedySetCover(table, members, elements, t);
  const best = smallestSetCover(members, elements);
  const largest = Math.max(...members.map((m) => m.length));
  let bound = 0.0;
  for (let k = 1; k < largest + 1; k++) {
    bound += 1.0 / k;
  }
  t.set('smallest cover', best.length);
  t.note(
    `Greedy took ${chosen.length} sets: ${names(chosen.map((s) => labels[s]))}. Trying every choice finds ` +
      `${best.length}: ${names(best.map((s) => labels[s]))}. The guarantee is a factor of at most ` +
      `1 + 1/2 + ... + 1/${largest} = ${decimal(bound)}`,
  );
}

// -- Christofides ------------------------------------------------------------------------------------

type Pair = [number, number];

function hasPair(pairs: Pair[], a: number, b: number): boolean {
  return pairs.some(([x, y]) => x === a && y === b);
}

/** City-block distance: a metric, so every detour is at least as long as the direct route. */
function distance(points: number[][], a: number, b: number): number {
  return Math.abs(points[a][0] - points[b][0]) + Math.abs(points[a][1] - points[b][1]);
}

/** Prim's minimum spanning tree from point 0, as (parent, child) pairs in the order they join. */
function spanningTree(points: number[][]): Pair[] {
  const n = points.length;
  const joined = new Array<boolean>(n).fill(false);
  const key = new Array<number>(n).fill(-1); // the shortest link from the tree to each point, or -1
  const parent = new Array<number>(n).fill(-1);
  key[0] = 0;
  const order: Pair[] = [];
  for (let i = 0; i < n; i++) {
    let u = -1;
    for (let v = 0; v < n; v++) {
      if (!joined[v] && key[v] >= 0 && (u === -1 || key[v] < key[u])) {
        u = v;
      }
    }
    joined[u] = true;
    if (parent[u] >= 0) {
      order.push([parent[u], u]);
    }
    for (let v = 0; v < n; v++) {
      const d = distance(points, u, v);
      if (!joined[v] && (key[v] < 0 || d < key[v])) {
        key[v] = d;
        parent[v] = u;
      }
    }
  }
  return order;
}

/** The pairing of the odd points with the least total distance, by trying every pairing. */
function bestMatching(points: number[][], odd: number[]): Pair[] {
  if (odd.length === 0) {
    return [];
  }
  const first = odd[0];
  let best: Pair[] = [];
  let bestLength = -1;
  for (let k = 1; k < odd.length; k++) {
    const rest = bestMatching(points, [...odd.slice(1, k), ...odd.slice(k + 1)]);
    let length = distance(points, first, odd[k]);
    let restLength = 0;
    for (const [a, b] of rest) {
      restLength += distance(points, a, b);
    }
    length += restLength;
    if (bestLength === -1 || length < bestLength) {
      bestLength = length;
      best = [[first, odd[k]], ...rest];
    }
  }
  return best;
}

/** Hierholzer's algorithm: a closed walk from point 0 that uses every link exactly once. */
function eulerCircuit(n: number, links: Pair[]): number[] {
  const around: number[][] = Array.from({ length: n }, () => []); // the links at each point, by number
  for (const [k, [a, b]] of links.entries()) {
    around[a].push(k);
    around[b].push(k);
  }
  const used = new Array<boolean>(links.length).fill(false);
  const nextLink = new Array<number>(n).fill(0);
  const stack = [0];
  const circuit: number[] = [];
  while (stack.length > 0) {
    const u = stack[stack.length - 1];
    while (nextLink[u] < around[u].length && used[around[u][nextLink[u]]]) {
      nextLink[u] += 1;
    }
    if (nextLink[u] === around[u].length) {
      circuit.push(stack.pop()!);
    } else {
      const k = around[u][nextLink[u]];
      used[k] = true;
      const [a, b] = links[k];
      stack.push(a === u ? b : a);
    }
  }
  circuit.reverse();
  return circuit;
}

function tourLength(points: number[][], tour: number[]): number {
  let total = 0;
  for (let i = 0; i < tour.length; i++) {
    total += distance(points, tour[i], tour[(i + 1) % tour.length]);
  }
  return total;
}

/** The length of the shortest tour, by trying every order of the points after the first. */
function shortestTour(points: number[][]): number {
  const n = points.length;
  let best = -1;
  const order: number[] = [];
  for (let p = 1; p < n; p++) {
    order.push(p);
  }

  const permute = (k: number): void => {
    if (k === order.length) {
      const length = tourLength(points, [0, ...order]);
      if (best === -1 || length < best) {
        best = length;
      }
      return;
    }
    for (let i = k; i < order.length; i++) {
      [order[k], order[i]] = [order[i], order[k]];
      permute(k + 1);
      [order[k], order[i]] = [order[i], order[k]];
    }
  };

  permute(0);
  return best;
}

function christofides(input: Input, t: Tracer): void {
  t.legend('tree', 'Spanning tree');
  t.legend('frontier', 'Odd degree');
  t.legend('path', 'Matching');
  t.legend('done', 'Tour');
  const points = input.points!;
  const size = input.size!;
  const n = points.length;
  const g = t.emptyGraph('g', false);
  for (let p = 0; p < n; p++) {
    g.addNode(String.fromCharCode('A'.charCodeAt(0) + p), 0.05 + (0.9 * points[p][0]) / size, 0.05 + (0.9 * points[p][1]) / size);
  }
  t.note('Distances are city-block distances, which obey the triangle inequality. Step 1: a minimum spanning tree');
  const tree = spanningTree(points);
  let treeWeight = 0;
  const degree = new Array<number>(n).fill(0);
  for (const [a, b] of tree) {
    g.addEdge(a, b, distance(points, a, b));
    g.markEdge(a, b, 'tree');
    treeWeight += distance(points, a, b);
    degree[a] += 1;
    degree[b] += 1;
  }
  t.set('tree', treeWeight);
  const odd: number[] = [];
  for (let p = 0; p < n; p++) {
    if (degree[p] % 2 === 1) {
      odd.push(p);
    }
  }
  for (const p of odd) {
    g.markNode(p, 'frontier');
  }
  t.note(`Step 2: ${odd.length} points have odd degree. Pair them up as cheaply as possible (tried every pairing)`);
  const matching = bestMatching(points, odd);
  let matchingWeight = 0;
  const doubled: Pair[] = []; // tree edges that the matching uses a second time
  for (const [a, b] of matching) {
    const d = distance(points, a, b);
    matchingWeight += d;
    if (hasPair(tree, a, b) || hasPair(tree, b, a)) {
      g.labelEdge(a, b, `${d} x2`); // the tree edge is used twice
      doubled.push([a, b]);
    } else {
      g.addEdge(a, b, d);
      g.markEdge(a, b, 'path');
    }
  }
  t.set('matching', matchingWeight);
  const links = [...tree, ...matching];
  const circuit = eulerCircuit(n, links);
  const walk = t.symbolList('Euler tour');
  t.note('Step 3: now every point has even degree, so one closed walk uses every edge once');
  for (const p of circuit) {
    walk.append(g.label(p));
  }
  t.note('Step 4: follow the walk, skipping points already visited. By the triangle inequality a shortcut is never longer');
  const tourList = t.symbolList('tour');
  const seen = new Array<boolean>(n).fill(false);
  const tour: number[] = [];
  for (const p of circuit.slice(0, -1)) {
    if (!seen[p]) {
      seen[p] = true;
      tour.push(p);
      tourList.append(g.label(p));
      g.markNode(p, 'done');
    }
  }
  const inTour = Array.from({ length: n }, () => new Array<boolean>(n).fill(false));
  for (let i = 0; i < n; i++) {
    const a = tour[i];
    const b = tour[(i + 1) % n];
    inTour[a][b] = true;
    inTour[b][a] = true;
  }
  for (const { u: a, v: b } of g.edges()) {
    if (inTour[a][b]) {
      inTour[a][b] = false; // drawn already
      inTour[b][a] = false;
      g.markEdge(a, b, 'done');
      if (hasPair(doubled, a, b) || hasPair(doubled, b, a)) {
        g.labelEdge(a, b, null);
      }
    } else {
      g.removeEdge(a, b);
    }
  }
  for (let i = 0; i < n; i++) {
    const a = tour[i];
    const b = tour[(i + 1) % n];
    if (inTour[a][b]) {
      inTour[a][b] = false;
      inTour[b][a] = false;
      g.addEdge(a, b, distance(points, a, b));
      g.markEdge(a, b, 'done');
    }
  }
  const length = tourLength(points, tour);
  t.set('tour', length);
  const best = shortestTour(points);
  t.set('shortest tour', best);
  t.note(
    `The tree weighs at most the shortest tour (${best}), the matching at most half of it, so the tour, ${length}, is ` +
      `at most 1.5 times the shortest. Trying every order: ratio ${decimal(length / best)}`,
  );
}

interface Input {
  problem: string;
  graph?: GraphSpec;
  elements?: number;
  sets?: { name: string; items: number[] }[];
  size?: number;
  points?: number[][];
}

export function run(input: Input, t: Tracer): void {
  const problem = input.problem;
  if (problem === 'vertex cover') {
    vertexCover(input, t);
  } else if (problem === 'set cover') {
    setCover(input, t);
  } else {
    christofides(input, t);
  }
}

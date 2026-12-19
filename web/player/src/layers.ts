// A layered drawing of a directed graph, as for a commit history, a build graph or a data-flow
// graph: every edge points one way (right, down, left or up), nodes sit in layers across that
// direction, and the order within each layer is chosen to cross as few edges as possible.
//
// Pure functions of the graph, so the picture of a graph that grows can be worked out once, from
// the graph as it ends up, and never jumps while nodes arrive.

import type { GraphLayout } from './model';

export interface Point {
  x: number;
  y: number;
}

/** World units the graph view draws positions 0..1 across, unless a layered graph needs more. */
export const GRAPH_WIDTH = 19;
export const GRAPH_HEIGHT = 10;

/** Gaps between layers and between neighbours in a layer, in world units: what a small graph gets, and the least a large one gets. */
const GAPS = {
  across: { main: [4.2, 2.0], cross: [2.3, 1.6] },
  down: { main: [2.6, 1.9], cross: [3.2, 1.9] },
};

/** The gap for `count` intervals in `room`: the generous one if it fits, less if need be, never below the least. */
function gap(count: number, room: number, [generous, least]: number[]): number {
  if (count <= 0) return generous;
  return Math.max(least, Math.min(generous, room / count));
}

/** Break cycles: an edge that closes a cycle (found by a depth-first search in node order) is turned round. */
function acyclic(n: number, edges: [number, number][]): [number, number][] {
  const out: number[][] = Array.from({ length: n }, () => []);
  for (const [u, v] of edges) out[u].push(v);
  const colour = new Array<number>(n).fill(0); // 0 unseen, 1 on the path, 2 finished
  const back = new Set<string>();
  for (let root = 0; root < n; root++) {
    if (colour[root]) continue;
    const stack: [number, number][] = [[root, 0]];
    colour[root] = 1;
    while (stack.length) {
      const top = stack[stack.length - 1];
      const [u, k] = top;
      if (k < out[u].length) {
        top[1]++;
        const v = out[u][k];
        if (colour[v] === 1) back.add(`${u},${v}`);
        else if (colour[v] === 0) {
          colour[v] = 1;
          stack.push([v, 0]);
        }
      } else {
        colour[u] = 2;
        stack.pop();
      }
    }
  }
  return edges.map(([u, v]) => (back.has(`${u},${v}`) ? [v, u] : [u, v]));
}

/** Layer of each node: the longest path to it from a node nothing points to. */
export function assignLayers(n: number, edges: [number, number][]): number[] {
  const preds: number[][] = Array.from({ length: n }, () => []);
  const succs: number[][] = Array.from({ length: n }, () => []);
  for (const [u, v] of edges) {
    succs[u].push(v);
    preds[v].push(u);
  }
  const layer = new Array<number>(n).fill(0);
  const waiting = preds.map((list) => list.length);
  const ready: number[] = [];
  for (let v = 0; v < n; v++) if (waiting[v] === 0) ready.push(v);
  const order: number[] = [];
  while (ready.length) {
    const u = ready.shift()!;
    order.push(u);
    for (const v of succs[u]) {
      layer[v] = Math.max(layer[v], layer[u] + 1);
      if (--waiting[v] === 0) ready.push(v);
    }
  }
  // A node that only points onwards sits just before the nearest node it points to, not far back
  // in the first layer, so its edges stay short.
  for (let k = order.length - 1; k >= 0; k--) {
    const u = order[k];
    if (preds[u].length === 0 && succs[u].length > 0) layer[u] = Math.min(...succs[u].map((v) => layer[v])) - 1;
  }
  return layer;
}

/** The number of crossings between two neighbouring layers, given each layer's order. */
function crossings(upper: number[], lower: number[], links: [number, number][]): number {
  const at = new Map<number, number>();
  upper.forEach((v, k) => at.set(v, k));
  lower.forEach((v, k) => at.set(v, k));
  const pairs = links.map(([a, b]) => [at.get(a)!, at.get(b)!]);
  let count = 0;
  for (let i = 0; i < pairs.length; i++) {
    for (let j = i + 1; j < pairs.length; j++) {
      const [a1, b1] = pairs[i];
      const [a2, b2] = pairs[j];
      if ((a1 - a2) * (b1 - b2) < 0) count++;
    }
  }
  return count;
}

/** Positions in order, at least 1 apart, as close as possible (least squares) to the wished-for ones. */
export function spaced(wished: number[]): number[] {
  // With q = wish - index the condition is that q does not decrease: pool adjacent violators.
  const blocks: { sum: number; size: number }[] = [];
  wished.forEach((w, k) => {
    blocks.push({ sum: w - k, size: 1 });
    while (blocks.length > 1) {
      const last = blocks[blocks.length - 1];
      const before = blocks[blocks.length - 2];
      if (before.sum / before.size <= last.sum / last.size) break;
      before.sum += last.sum;
      before.size += last.size;
      blocks.pop();
    }
  });
  const out: number[] = [];
  for (const block of blocks) for (let k = 0; k < block.size; k++) out.push(block.sum / block.size + out.length);
  return out;
}

/**
 * Positions in 0..1 for a graph drawn in layers, within a box of `width` by `height` world units:
 * the usual box of a graph, or a larger one for a graph with many layers or wide ones, so that nodes
 * never crowd. `fixed` gives positions (0..1 in that box) some nodes must keep, and null for the
 * others. Cycles are tolerated: an edge that closes one is drawn against the flow.
 */
export function layeredLayout(
  n: number, links: [number, number][], direction: GraphLayout, fixed: (Point | null)[] = [],
): { points: Point[]; width: number; height: number } {
  if (n === 0) return { points: [], width: GRAPH_WIDTH, height: GRAPH_HEIGHT };
  const unique = new Set<string>();
  const edges: [number, number][] = [];
  for (const [u, v] of links) {
    const key = `${u},${v}`;
    if (u === v || u < 0 || v < 0 || u >= n || v >= n || unique.has(key)) continue;
    unique.add(key);
    edges.push([u, v]);
  }
  const forward = acyclic(n, edges);
  const layer = assignLayers(n, forward);
  const layers = Math.max(...layer) + 1;

  // An edge that spans several layers passes through a placeholder in each layer between, so the
  // ordering keeps room for it.
  const levelOf = [...layer];
  const segments: [number, number][] = [];
  let count = n;
  for (const [u, v] of forward) {
    let from = u;
    for (let l = layer[u] + 1; l < layer[v]; l++) {
      const dummy = count++;
      levelOf.push(l);
      segments.push([from, dummy]);
      from = dummy;
    }
    segments.push([from, v]);
  }
  const preds: number[][] = Array.from({ length: count }, () => []);
  const succs: number[][] = Array.from({ length: count }, () => []);
  for (const [a, b] of segments) {
    succs[a].push(b);
    preds[b].push(a);
  }

  // Start in the order the nodes were made, placeholders after the node they come from.
  const rows: number[][] = Array.from({ length: layers }, () => []);
  for (let v = 0; v < count; v++) rows[levelOf[v]].push(v);
  const position = new Array<number>(count).fill(0);
  const renumber = () => rows.forEach((row) => row.forEach((v, k) => (position[v] = k)));
  renumber();
  const total = () => {
    let sum = 0;
    for (let l = 0; l + 1 < layers; l++) {
      sum += crossings(rows[l], rows[l + 1], segments.filter(([a]) => levelOf[a] === l));
    }
    return sum;
  };
  const mean = (list: number[], fallback: number) =>
    list.length ? list.reduce((sum, v) => sum + position[v], 0) / list.length : fallback;

  let best = rows.map((row) => [...row]);
  let fewest = total();
  for (let sweep = 0; sweep < 24 && fewest > 0; sweep++) {
    const down = sweep % 2 === 0;
    const sequence = down ? rows.keys() : [...rows.keys()].reverse();
    for (const l of sequence) {
      if ((down && l === 0) || (!down && l === layers - 1)) continue;
      const row = rows[l];
      const key = new Map(row.map((v) => [v, mean(down ? preds[v] : succs[v], position[v])]));
      row.sort((a, b) => key.get(a)! - key.get(b)! || position[a] - position[b]);
      row.forEach((v, k) => (position[v] = k));
    }
    const now = total();
    if (now < fewest) {
      fewest = now;
      best = rows.map((row) => [...row]);
    }
  }
  best.forEach((row, l) => (rows[l] = row));
  renumber();

  // Across the layers: each node moves towards the middle of its neighbours, keeping its order
  // and a gap of at least 1, so a chain lies straight and a branch fans out evenly.
  const across = position.map((k) => k);
  for (let round = 0; round < 16; round++) {
    const down = round % 2 === 0;
    const sequence = down ? [...rows.keys()] : [...rows.keys()].reverse();
    for (const l of sequence) {
      const row = rows[l];
      const wished = row.map((v) => {
        const near = [...preds[v], ...succs[v]];
        const towards = down ? preds[v] : succs[v];
        const list = towards.length ? towards : near;
        return list.length ? list.reduce((sum, w) => sum + across[w], 0) / list.length : across[v];
      });
      spaced(wished).forEach((p, k) => (across[row[k]] = p));
    }
  }

  // Generous gaps for a small graph, centred in the usual box; for a large one, gaps that fit, down
  // to a least gap, beyond which the box grows.
  const horizontal = direction === 'layers' || direction === 'layers-left';
  const gaps = horizontal ? GAPS.across : GAPS.down;
  let low = Infinity;
  let high = -Infinity;
  for (let v = 0; v < n; v++) {
    low = Math.min(low, across[v]);
    high = Math.max(high, across[v]);
  }
  const mainRoom = 0.88 * (horizontal ? GRAPH_WIDTH : GRAPH_HEIGHT);
  const crossRoom = 0.84 * (horizontal ? GRAPH_HEIGHT : GRAPH_WIDTH);
  const mainGap = gap(layers - 1, mainRoom, gaps.main);
  const crossGap = gap(high - low, crossRoom, gaps.cross);
  const mainLength = Math.max(mainRoom, (layers - 1) * mainGap) / 0.88;
  const crossLength = Math.max(crossRoom, (high - low) * crossGap) / 0.84;
  const out: Point[] = [];
  for (let v = 0; v < n; v++) {
    const main = 0.5 + ((layer[v] - (layers - 1) / 2) * mainGap) / mainLength;
    const side = 0.5 + ((across[v] - (low + high) / 2) * crossGap) / crossLength;
    const point =
      direction === 'layers' ? { x: main, y: side }
        : direction === 'layers-left' ? { x: 1 - main, y: side }
          : direction === 'layers-down' ? { x: side, y: main }
            : { x: side, y: 1 - main };
    out.push(fixed[v] ?? point);
  }
  return horizontal
    ? { points: out, width: mainLength, height: crossLength }
    : { points: out, width: crossLength, height: mainLength };
}

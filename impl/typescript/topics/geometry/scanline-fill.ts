// Scanline polygon fill: paint a polygon row by row, between the edges that cross each row.
//
// An edge table files every edge under the lowest row it reaches. Sweeping up the rows, edges
// join the active edge list when their row comes and leave it after their top. Sorted by where
// they cross the row, the active edges pair up: the pixels between the first and second are
// inside, between the third and fourth, and so on. Each edge's crossing moves by a fixed step
// from one row to the next, kept as an exact fraction in integers.
import type { TracedBuckets, TracedGrid, Tracer } from '#algoviz';

const LABELS = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ';

/** Edge i of an n-cornered polygon runs from corner i to the next corner, so AB, BC, ..., and back to A. */
function edgeName(i: number, n: number): string {
  return LABELS[i] + LABELS[(i + 1) % n];
}

/** The smallest integer at least a / b, for a >= 0 and b > 0. */
function ceilDiv(a: number, b: number): number {
  return Math.floor((a + b - 1) / b);
}

/**
 * File every edge that is not horizontal under its lowest row. Returns them as [yMax, num, dy, dx]:
 * the edge crosses row y at x = num / dy, and num grows by dx from one row to the next.
 */
function buildEdgeTable(table: TracedBuckets, polygon: [number, number][], yLow: number): number[][] {
  const edges: number[][] = [];
  const n = polygon.length;
  for (let i = 0; i < n; i++) {
    let [xa, ya] = polygon[i];
    let [xb, yb] = polygon[(i + 1) % n];
    if (ya > yb) {
      [xa, ya, xb, yb] = [xb, yb, xa, ya];
    }
    edges.push([yb, xa * (yb - ya), yb - ya, xb - xa]);
    if (ya !== yb) {
      table.put(ya - yLow, i, null, edgeName(i, n));
    }
  }
  return edges;
}

/** Does edge a cross the row left of edge b? Ties go to the edge that leans further left, then the first. */
function comesBefore(edges: number[][], a: number, b: number): boolean {
  const [, numA, dyA, dxA] = edges[a];
  const [, numB, dyB, dxB] = edges[b];
  if (numA * dyB !== numB * dyA) {
    return numA * dyB < numB * dyA;
  }
  if (dxA * dyB !== dxB * dyA) {
    return dxA * dyB < dxB * dyA;
  }
  return a < b;
}

/**
 * Fill the polygon with the even-odd rule. A pixel is filled when its centre is inside, or on a
 * left or bottom edge. Returns the number of pixels filled.
 */
function scanlineFill(
  pixels: TracedGrid, table: TracedBuckets, activeEdges: TracedGrid, t: Tracer, polygon: [number, number][],
): number {
  const n = polygon.length;
  const yLow = Math.min(...polygon.map(([, y]) => y));
  const yHigh = Math.max(...polygon.map(([, y]) => y));
  const edges = buildEdgeTable(table, polygon, yLow);
  const rows = new Array<number>(n).fill(-1); // each edge's row in the active edges table; horizontal edges have none
  let count = 0;
  for (let i = 0; i < n; i++) {
    if (edges[i][2] !== 0) {
      rows[i] = count;
      count++;
    }
  }
  let active: number[] = [];
  let filled = 0;
  for (let y = yLow; y < yHigh; y++) {
    t.set('y', y);
    // Edges whose lowest row this is join the active list.
    const bucket = y - yLow;
    while (table.size(bucket) > 0) {
      const i = table.peekKey(bucket, 0);
      table.remove(bucket, 0);
      active.push(i);
      const [yMax, num, dy, dx] = edges[i];
      activeEdges.setReal(rows[i], 0, num / dy);
      activeEdges.setReal(rows[i], 1, dx / dy);
      activeEdges.set(rows[i], 2, yMax);
    }
    // Keep the list sorted by where each edge crosses this row (insertion sort: it is nearly sorted).
    for (let k = 1; k < active.length; k++) {
      let j = k;
      while (j > 0 && comesBefore(edges, active[j], active[j - 1])) {
        [active[j], active[j - 1]] = [active[j - 1], active[j]];
        j--;
      }
    }
    t.set('active edges', active.map((i) => edgeName(i, n)).join(' '));
    // Fill between the first and second crossing, the third and fourth, and so on.
    const r = pixels.rows() - 1 - y;
    for (let k = 0; k < active.length - 1; k += 2) {
      const left = edges[active[k]];
      const right = edges[active[k + 1]];
      activeEdges.mark(rows[active[k]], 0, 'active');
      activeEdges.mark(rows[active[k + 1]], 0, 'active');
      for (let x = ceilDiv(left[1], left[2]); x < ceilDiv(right[1], right[2]); x++) {
        pixels.mark(r, x, 'done');
        filled++;
      }
      activeEdges.mark(rows[active[k]], 0, 'idle');
      activeEdges.mark(rows[active[k + 1]], 0, 'idle');
    }
    // Edges whose top is the next row leave; the others step their crossing along.
    const still: number[] = [];
    for (const i of active) {
      if (edges[i][0] === y + 1) {
        activeEdges.clear(rows[i], 0);
        activeEdges.clear(rows[i], 1);
        activeEdges.clear(rows[i], 2);
        activeEdges.mark(rows[i], 0, 'rejected');
      } else {
        edges[i][1] += edges[i][3];
        activeEdges.setReal(rows[i], 0, edges[i][1] / edges[i][2]);
        still.push(i);
      }
    }
    active = still;
  }
  t.set('filled', filled);
  return filled;
}

interface Input {
  width: number;
  height: number;
  polygon: [number, number][];
}

export function run(input: Input, t: Tracer): void {
  t.legend('target', 'Corner');
  t.legend('done', 'Filled');
  t.legend('active', 'Span ends');
  t.legend('rejected', 'Finished');
  const width = input.width;
  const height = input.height;
  const polygon = input.polygon;
  const n = polygon.length;
  const rowLabels: string[] = [];
  for (let y = height - 1; y >= 0; y--) {
    rowLabels.push(String(y));
  }
  const colLabels: string[] = [];
  for (let x = 0; x < width; x++) {
    colLabels.push(String(x));
  }
  const pixels = t.table('pixels', rowLabels, colLabels);
  for (const [x, y] of polygon) {
    pixels.mark(height - 1 - y, x, 'target');
  }
  const yLow = Math.min(...polygon.map(([, y]) => y));
  const yHigh = Math.max(...polygon.map(([, y]) => y));
  const bucketLabels: string[] = [];
  for (let y = yLow; y < yHigh; y++) {
    bucketLabels.push(`y=${y}`);
  }
  const table = t.buckets('edge table', yHigh - yLow, bucketLabels);
  const names: string[] = [];
  for (let i = 0; i < n; i++) {
    if (polygon[i][1] !== polygon[(i + 1) % n][1]) {
      names.push(edgeName(i, n));
    }
  }
  const activeEdges = t.table('active edges', names, ['x', 'dx/dy', 'y max']);
  scanlineFill(pixels, table, activeEdges, t, polygon);
}

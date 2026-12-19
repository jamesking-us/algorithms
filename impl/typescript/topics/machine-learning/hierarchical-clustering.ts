// Hierarchical clustering: start with every point on its own and keep merging the two closest clusters.
import type { PlaneSpec, TracedGrid, TracedNode, TracedNodes, TracedPlane, Tracer } from '#algoviz';

const LETTERS = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ';

function squaredDistance(plane: TracedPlane, a: number, b: number): number {
  const dx = plane.x(a) - plane.x(b);
  const dy = plane.y(a) - plane.y(b);
  return dx * dx + dy * dy;
}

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

/** Single linkage keeps the nearer of two distances, complete linkage the farther. */
function linked(linkage: string, a: number, b: number): number {
  if (linkage === 'single') {
    return Math.min(a, b);
  }
  return Math.max(a, b);
}

/** Whether a distance is a better witness than the best so far: nearer for single linkage, farther for complete. */
function beats(linkage: string, distance: number, best: number): boolean {
  return linkage === 'single' ? distance < best : distance > best;
}

/** The two points, one from each cluster, whose distance is the clusters' linkage distance. */
function witnesses(plane: TracedPlane, linkage: string, first: number[], second: number[]): [number, number] {
  let best: [number, number] = [first[0], second[0]];
  let bestDistance = squaredDistance(plane, first[0], second[0]);
  for (const p of first) {
    for (const q of second) {
      const distance = squaredDistance(plane, p, q);
      if (beats(linkage, distance, bestDistance)) {
        best = [p, q];
        bestDistance = distance;
      }
    }
  }
  return best;
}

/**
 * Merge clusters until `clusters` are left, and return them.
 *
 * The table keeps the distance between every two clusters, in the row of the lower-numbered
 * one. When clusters i and j merge, the result takes row i, row j is emptied, and the new
 * cluster's distance to every other cluster comes from the two old ones (Lance-Williams).
 */
function agglomerate(
  plane: TracedPlane,
  table: TracedGrid,
  tree: TracedNodes,
  t: Tracer,
  points: number[],
  linkage: string,
  clusters: number,
): number[][] {
  const n = points.length;
  const members = points.map((p) => [p]);
  const roots: (TracedNode | null)[] = points.map((_, i) => tree.create(1, LETTERS[i]));
  const alive = new Array<boolean>(n).fill(true);

  // Measure every pair once. Distances are squared: squaring keeps their order, so every merge is the same.
  for (let i = 0; i < n; i++) {
    for (let j = i + 1; j < n; j++) {
      plane.pair(points[i], points[j]);
      table.setReal(i, j, squaredDistance(plane, points[i], points[j]));
    }
  }

  let left = n;
  let merges = 0;
  while (left > clusters) {
    // The closest two clusters still alive; the first such pair in reading order wins a tie.
    let bestI = -1;
    let bestJ = -1;
    for (let i = 0; i < n; i++) {
      for (let j = i + 1; j < n; j++) {
        if (alive[i] && alive[j] && (bestI < 0 || table.realValue(i, j) < table.realValue(bestI, bestJ))) {
          bestI = i;
          bestJ = j;
        }
      }
    }
    const distance = table.getReal(bestI, bestJ);
    table.mark(bestI, bestJ, 'path');
    t.set('merge distance', distance);
    const [p, q] = witnesses(plane, linkage, members[bestI], members[bestJ]);
    plane.pair(p, q);
    merges += 1;
    plane.path('merge ' + String(merges), [
      [plane.x(p), plane.y(p)],
      [plane.x(q), plane.y(q)],
    ]);

    const node = tree.create(members[bestI].length + members[bestJ].length, decimal(distance));
    node.setChild('a', roots[bestI]);
    node.setChild('b', roots[bestJ]);
    roots[bestI] = node;
    roots[bestJ] = null;
    members[bestI] = [...members[bestI], ...members[bestJ]];
    alive[bestJ] = false;
    left -= 1;

    // The merged cluster's distance to each other cluster, then row and column j are no longer needed.
    for (let c = 0; c < n; c++) {
      if (alive[c] && c !== bestI) {
        const toI = table.getReal(Math.min(bestI, c), Math.max(bestI, c));
        const toJ = table.getReal(Math.min(bestJ, c), Math.max(bestJ, c));
        table.setReal(Math.min(bestI, c), Math.max(bestI, c), linked(linkage, toI, toJ));
      }
    }
    for (let c = 0; c < n; c++) {
      if (alive[c] || c === bestI) {
        table.clear(Math.min(bestJ, c), Math.max(bestJ, c));
      }
    }
    table.mark(bestI, bestJ, 'idle');
  }

  const result: number[][] = [];
  for (let i = 0; i < n; i++) {
    if (alive[i]) {
      for (const p of members[i]) {
        plane.group(p, result.length);
      }
      result.push(members[i]);
    }
  }
  return result;
}

interface Input {
  plane: PlaneSpec;
  points: [number, number][];
  linkage: string;
  clusters: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('path', 'Closest pair');
  const plane = t.plane('data', input.plane);
  const points: number[] = [];
  for (const [x, y] of input.points) {
    points.push(plane.add(x, y, LETTERS[points.length]));
  }
  const names = points.map((_, i) => LETTERS[i]);
  const table = t.table('distances', names, names);
  const tree = t.nodes('dendrogram', 'tree');
  t.set('linkage', input.linkage);
  agglomerate(plane, table, tree, t, points, input.linkage, input.clusters);
}

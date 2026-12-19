// Maximal marginal relevance: rerank retrieved candidates so that the picks are relevant to the
// query but not copies of each other. Each pick maximises lambda x relevance minus (1 - lambda) x
// similarity to the most similar candidate already picked.
import type { PlaneSpec, TracedGrid, TracedPlane, Tracer } from '#algoviz';

const NAMES = 'ABCDEFGHIJKLMNOP';
const RELEVANCE = 0;
const REPEAT = 1;
const SCORE = 2;
const PICK = 3;

/** 1 for two points in the same place, falling towards 0 as they move apart: 1 / (1 + distance squared). */
function similarity(plane: TracedPlane, a: number, b: number): number {
  const dx = plane.x(a) - plane.x(b);
  const dy = plane.y(a) - plane.y(b);
  return 1.0 / (1.0 + dx * dx + dy * dy);
}

/** Pick k candidates one at a time, each the best trade of relevance against repeating an earlier pick.
 *
 * `weight` is lambda: 1 ranks by relevance alone, 0 by difference from the earlier picks alone.
 * Of two candidates with equal scores the earlier is picked. */
function rerank(plane: TracedPlane, table: TracedGrid, query: number, points: number[], weight: number, k: number): number[] {
  const relevance: number[] = [];
  for (let i = 0; i < points.length; i++) {
    plane.pair(query, points[i]);
    relevance.push(similarity(plane, query, points[i]));
    table.setReal(i, RELEVANCE, relevance[i]);
  }

  const picked: number[] = [];
  const taken = new Array<boolean>(points.length).fill(false);
  while (picked.length < k && picked.length < points.length) {
    let best = -1;
    let bestScore = 0.0;
    for (let i = 0; i < points.length; i++) {
      if (taken[i]) {
        continue;
      }
      // How much candidate i repeats what is already picked: its similarity to the closest pick.
      let repeat = 0.0;
      let closest = -1;
      for (const p of picked) {
        const s = similarity(plane, points[i], points[p]);
        if (closest < 0 || s > repeat) {
          repeat = s;
          closest = p;
        }
      }
      if (closest >= 0) {
        plane.pair(points[i], points[closest]);
        table.setReal(i, REPEAT, repeat);
      }
      const score = weight * relevance[i] - (1.0 - weight) * repeat;
      table.setReal(i, SCORE, score);
      if (best < 0 || score > bestScore) {
        best = i;
        bestScore = score;
      }
    }
    picked.push(best);
    taken[best] = true;
    plane.mark(points[best], 'path');
    table.set(best, PICK, picked.length);
    table.mark(best, PICK, 'path');
  }
  return picked;
}

interface Input {
  plane: PlaneSpec;
  candidates: [number, number][];
  query: [number, number];
  lambda: number;
  k: number;
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('candidates', input.plane);
  const count = input.candidates.length;
  const table = t.table('scores', Array.from({ length: count }, (_, i) => NAMES[i]), ['relevance', 'repeats a pick', 'score', 'pick']);
  t.legend('path', 'Picked');
  t.legend('target', 'Query');
  const points: number[] = [];
  for (let i = 0; i < count; i++) {
    points.push(plane.add(input.candidates[i][0], input.candidates[i][1], NAMES[i]));
  }
  const query = plane.add(input.query[0], input.query[1], 'q', 'diamond');
  plane.mark(query, 'target');
  t.set('lambda', input.lambda);
  t.set('k', input.k);
  const picked = rerank(plane, table, query, points, input.lambda, input.k);
  t.set('picks', picked.map((i) => NAMES[i]).join(', '));
}

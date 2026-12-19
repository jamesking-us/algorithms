// Embedding similarity search: rank texts by the cosine of the angle between each text's embedding
// vector and the query's, and keep the k best. The vectors are given; a real system gets them from a model.
import type { PlaneSpec, TracedGrid, TracedPlane, Tracer } from '#algoviz';

const NAMES = 'ABCDEFGHIJKLMNOP';
const DOT = 0;
const LENGTH2 = 1;
const COSINE = 2;
const RANK = 3;

/** Newton's method with a fixed number of steps, so that every language gets the same digits. */
function squareRoot(x: number): number {
  if (x <= 0.0) {
    return 0.0;
  }
  let root = x > 1.0 ? x : 1.0;
  for (let i = 0; i < 40; i++) {
    root = 0.5 * (root + x / root);
  }
  return root;
}

/** The cosine of the angle between two vectors, from their dot product and squared lengths. */
function cosine(dot: number, length2: number, queryLength2: number): number {
  if (length2 * queryLength2 <= 0.0) {
    return 0.0; // a vector of length zero points nowhere: call it unrelated
  }
  return dot / squareRoot(length2 * queryLength2);
}

/** Is vector a at a smaller angle to the query than vector b?
 *
 * The query's length is the same on both sides, so this compares dot·|dot| / length², which is
 * the cosine squared with its sign kept. Cross-multiplying leaves no division and no square root. */
function moreSimilar(dotA: number, length2A: number, dotB: number, length2B: number): boolean {
  return dotA * Math.abs(dotA) * length2B > dotB * Math.abs(dotB) * length2A;
}

/** The k vectors most similar to the query, most similar first. Of two equally similar, the earlier comes first. */
function topK(plane: TracedPlane, table: TracedGrid, query: number, points: number[], k: number): number[] {
  const qx = plane.x(query);
  const qy = plane.y(query);
  const queryLength2 = qx * qx + qy * qy;
  const dots: number[] = [];
  const lengths: number[] = [];
  const best: number[] = [];
  for (let i = 0; i < points.length; i++) {
    plane.pair(query, points[i]);
    const x = plane.x(points[i]);
    const y = plane.y(points[i]);
    const dot = qx * x + qy * y;
    const length2 = x * x + y * y;
    table.setReal(i, DOT, dot);
    table.setReal(i, LENGTH2, length2);
    table.setReal(i, COSINE, cosine(dot, length2, queryLength2));
    dots.push(dot);
    lengths.push(length2 > 0.0 ? length2 : 1.0);
    // Find where this vector belongs among the best found so far.
    let place = best.length;
    while (place > 0 && moreSimilar(dot, lengths[i], dots[best[place - 1]], lengths[best[place - 1]])) {
      place--;
    }
    if (place < k) {
      best.splice(place, 0, i);
      plane.mark(points[i], 'frontier');
      if (best.length > k) {
        plane.mark(points[best[k]], 'idle');
        best.pop();
      }
    }
  }
  return best;
}

interface Text {
  text: string;
  vector: [number, number];
}

interface Input {
  plane: PlaneSpec;
  texts: Text[];
  query: Text;
  k: number;
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('embeddings', input.plane);
  const texts = input.texts;
  const rows = texts.map((text, i) => `${NAMES[i]}: ${text.text}`);
  const table = t.table('similarity', rows, ['dot product', 'length squared', 'cosine', 'rank']);
  t.legend('frontier', 'Among the k best so far');
  t.legend('path', 'In the top k');
  t.legend('target', 'Query');
  const points: number[] = [];
  for (let i = 0; i < texts.length; i++) {
    const x = texts[i].vector[0];
    const y = texts[i].vector[1];
    points.push(plane.add(x, y, NAMES[i]));
    plane.path(`vector ${NAMES[i]}`, [[0.0, 0.0], [x, y]]);
  }
  const qx = input.query.vector[0];
  const qy = input.query.vector[1];
  const query = plane.add(qx, qy, 'q', 'diamond');
  plane.mark(query, 'target');
  plane.path('query vector', [[0.0, 0.0], [qx, qy]], false, 'target');
  t.set('query', input.query.text);
  t.set('k', input.k);

  const best = topK(plane, table, query, points, input.k);
  for (let rank = 0; rank < best.length; rank++) {
    const i = best[rank];
    table.set(i, RANK, rank + 1);
    table.mark(i, RANK, 'path');
    plane.mark(points[i], 'path');
    plane.path(`vector ${NAMES[i]}`, [[0.0, 0.0], [plane.x(points[i]), plane.y(points[i])]], false, 'path');
  }
  t.set('top k', best.map((i) => NAMES[i]).join(', '));
}

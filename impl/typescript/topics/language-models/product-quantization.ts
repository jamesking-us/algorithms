// Product quantization: compress vectors for nearest-neighbour search. Each vector is cut into a few parts;
// k-means over each part separately gives a small codebook of centroids, and a vector is stored as the number of
// the nearest centroid in each part, a few small numbers in place of all its coordinates. To search, the squared
// distance from the query's part to every centroid of that part goes in a lookup table once; the distance to any
// stored vector is then the sum of one table entry per part (asymmetric distance: the query is not compressed).
// The ranking this gives is compared with exact search.
//
// The plane shows the first part only (its first two coordinates): its points coloured by code, its centroids and
// the query. The other parts are trained the same way without being drawn.
import { Prng, type PlaneSpec, type TracedPlane, type Tracer } from '#algoviz';

const LOW = 0.0; // the range the data is drawn from
const HIGH = 10.0;

/** The squared Euclidean distance between two vectors of the same length. */
function squared(a: number[], b: number[]): number {
  let total = 0.0;
  for (let k = 0; k < a.length; k++) {
    const d = a[k] - b[k];
    total += d * d;
  }
  return total;
}

/** The centroid closest to the point; the first of them if several are equally close. */
function nearest(point: number[], centroids: number[][]): number {
  let best = 0;
  let bestDistance = squared(point, centroids[0]);
  for (let c = 1; c < centroids.length; c++) {
    const distance = squared(point, centroids[c]);
    if (distance < bestDistance) {
      best = c;
      bestDistance = distance;
    }
  }
  return best;
}

/** Vector numbers from the nearest to the farthest; equal distances keep their order. */
function ranked(distances: number[]): number[] {
  const order: number[] = [];
  for (let i = 0; i < distances.length; i++) {
    let k = order.length;
    while (k > 0 && distances[order[k - 1]] > distances[i]) {
      k -= 1;
    }
    order.splice(k, 0, i);
  }
  return order;
}

/** One vector: around a randomly chosen centre, or anywhere in the range. */
function draw(prng: Prng, dims: number, clustered: boolean, centres: number[][], spread: number): number[] {
  const vector: number[] = [];
  if (clustered) {
    const centre = centres[prng.nextInt(centres.length)];
    for (let k = 0; k < dims; k++) {
      vector.push(centre[k] + spread * prng.nextGaussian());
    }
    return vector;
  }
  for (let k = 0; k < dims; k++) {
    vector.push(LOW + (HIGH - LOW) * prng.nextDouble());
  }
  return vector;
}

/** Lloyd's k-means, started from k distinct points chosen at random. With a plane, the points' groups and
 * the centroids (drawn from point number points.length on) are shown as they change. */
function kmeans(
  points: number[][],
  k: number,
  iterations: number,
  prng: Prng,
  plane: TracedPlane | null,
  t: Tracer,
): [number[][], number[]] {
  const starts: number[] = [];
  while (starts.length < k) {
    const i = prng.nextInt(points.length);
    if (!starts.includes(i)) {
      starts.push(i);
    }
  }
  const centroids = starts.map((i) => [...points[i]]);
  const shown: number[] = [];
  if (plane !== null) {
    for (let c = 0; c < k; c++) {
      shown.push(plane.add(centroids[c][0], centroids[c][1], `c${c}`, 'diamond'));
    }
  }
  const codes = new Array<number>(points.length).fill(-1);
  for (let iteration = 1; iteration <= iterations; iteration++) {
    let changed = 0;
    for (let i = 0; i < points.length; i++) {
      const code = nearest(points[i], centroids);
      if (code !== codes[i]) {
        codes[i] = code;
        changed += 1;
        if (plane !== null) {
          plane.group(i, code);
        }
      }
    }
    if (plane !== null) {
      t.set('iteration', iteration);
      t.set('codes changed', changed);
    }
    if (changed === 0) {
      break;
    }
    for (let c = 0; c < k; c++) {
      let members = 0;
      const mean = new Array<number>(centroids[c].length).fill(0.0);
      for (let i = 0; i < points.length; i++) {
        if (codes[i] === c) {
          members += 1;
          for (let d = 0; d < mean.length; d++) {
            mean[d] += points[i][d];
          }
        }
      }
      if (members > 0) {
        // an empty cluster keeps its centroid
        centroids[c] = mean.map((x) => x / members);
        if (plane !== null) {
          plane.move(shown[c], centroids[c][0], centroids[c][1]);
        }
      }
    }
  }
  return [centroids, codes];
}

/** For one more query, untraced: how many of the true `top` nearest vectors the codes also rank in the top. */
function overlap(query: number[], vectors: number[][], codebooks: number[][][], codes: number[][], top: number): number {
  const parts = codebooks.length;
  const width = Math.floor(query.length / parts);
  const approximate = new Array<number>(vectors.length).fill(0.0);
  const exact = new Array<number>(vectors.length).fill(0.0);
  for (let i = 0; i < vectors.length; i++) {
    for (let m = 0; m < parts; m++) {
      approximate[i] += squared(query.slice(m * width, (m + 1) * width), codebooks[m][codes[m][i]]);
    }
    exact[i] = squared(vectors[i], query);
  }
  const truth = ranked(exact).slice(0, top);
  let found = 0;
  for (const i of ranked(approximate).slice(0, top)) {
    if (truth.includes(i)) {
      found += 1;
    }
  }
  return found;
}

/** The number to two decimal places without trailing zeros, written the same way in every language. */
function decimal(value: number): string {
  const hundredths = Math.trunc(Math.abs(value) * 100.0 + 0.5);
  let text = String(Math.floor(hundredths / 100));
  if (hundredths % 100 !== 0) {
    text += '.' + String(Math.floor((hundredths % 100) / 10));
    if (hundredths % 10 !== 0) {
      text += String(hundredths % 10);
    }
  }
  return value < 0.0 && hundredths > 0 ? '-' + text : text;
}

interface Input {
  seed: number;
  count: number;
  dims: number;
  parts: number;
  centroids: number;
  data: string;
  clusters: number;
  spread: number;
  plane: PlaneSpec;
  iterations: number;
  top: number;
  more_queries: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('target', 'Among the true nearest');
  t.legend('rejected', 'Not among the true nearest');
  const prng = new Prng(input.seed);
  const count = input.count;
  const dims = input.dims;
  const parts = input.parts;
  const k = input.centroids;
  const width = Math.floor(dims / parts);
  const clustered = input.data === 'clustered';
  const centres: number[][] = [];
  for (let c = 0; c < input.clusters; c++) {
    const centre: number[] = [];
    for (let d = 0; d < dims; d++) {
      centre.push(LOW + 1.0 + (HIGH - LOW - 2.0) * prng.nextDouble());
    }
    centres.push(centre);
  }
  const vectors: number[][] = [];
  for (let i = 0; i < count; i++) {
    vectors.push(draw(prng, dims, clustered, centres, input.spread));
  }
  const query = draw(prng, dims, clustered, centres, input.spread);
  const names = vectors.map((_, i) => `v${i + 1}`);
  const plane = t.plane('part 1', input.plane);
  for (let i = 0; i < count; i++) {
    plane.add(vectors[i][0], vectors[i][1], names[i]);
  }
  const q = plane.add(query[0], query[1], 'q', 'diamond');
  plane.mark(q, 'target');
  // Train one codebook per part; only the first is drawn.
  const codebooks: number[][][] = [];
  const codes: number[][] = [];
  for (let m = 0; m < parts; m++) {
    const sub = vectors.map((v) => v.slice(m * width, (m + 1) * width));
    if (m === 1) {
      t.note(`Part 1 has its ${k} centroids. The other parts are trained the same way, without being drawn`);
    }
    const [centroids, partCodes] = kmeans(sub, k, input.iterations, prng, m === 0 ? plane : null, t);
    codebooks.push(centroids);
    codes.push(partCodes);
  }
  const partNames = Array.from({ length: parts }, (_, m) => `part ${m + 1}`);
  const stored = t.table('codes', names, [...partNames, 'PQ', 'exact']);
  for (let i = 0; i < count; i++) {
    for (let m = 0; m < parts; m++) {
      stored.set(i, m, codes[m][i]);
    }
  }
  t.note(`Each vector of ${dims} numbers is now stored as ${parts} codes of 0 to ${k - 1}`);
  const lookup = t.table(
    'query to centroids',
    partNames,
    Array.from({ length: k }, (_, c) => `c${c}`),
  );
  for (let m = 0; m < parts; m++) {
    const part = query.slice(m * width, (m + 1) * width);
    for (let c = 0; c < k; c++) {
      lookup.setReal(m, c, squared(part, codebooks[m][c]));
    }
  }
  const approximate = new Array<number>(count).fill(0.0);
  const exact = new Array<number>(count).fill(0.0);
  for (let i = 0; i < count; i++) {
    for (let m = 0; m < parts; m++) {
      approximate[i] += lookup.getReal(m, codes[m][i]);
    }
    stored.setReal(i, parts, approximate[i]);
    exact[i] = squared(vectors[i], query);
    stored.setReal(i, parts + 1, exact[i]);
  }
  const byPq = ranked(approximate);
  const byExact = ranked(exact);
  const top = input.top;
  const results = t.table(
    'nearest',
    Array.from({ length: top }, (_, r) => String(r + 1)),
    ['exact', 'PQ'],
  );
  let found = 0;
  for (let r = 0; r < top; r++) {
    results.setText(r, 0, names[byExact[r]]);
    results.setText(r, 1, names[byPq[r]]);
    if (byExact.slice(0, top).includes(byPq[r])) {
      found += 1;
      results.mark(r, 1, 'target');
    } else {
      results.mark(r, 1, 'rejected');
    }
  }
  plane.mark(byExact[0], 'target');
  t.note(
    `Of the ${top} true nearest vectors, product quantization ranks ${found} in its top ${top}, ` +
      `reading ${parts} table entries per vector instead of ${dims} coordinates`,
  );
  const others = input.more_queries;
  let total = 0;
  for (let o = 0; o < others; o++) {
    total += overlap(draw(prng, dims, clustered, centres, input.spread), vectors, codebooks, codes, top);
  }
  t.note(
    `Over ${others} more queries drawn the same way, it ranks ${decimal(total / others)} of the true ${top} ` +
      `in its top ${top} on average`,
  );
}

// Rotary position encoding: a query at position m and a key at position n are each turned by an
// angle proportional to their position before their dot product is taken. The product then depends
// only on the distance n - m: move both by the same amount and the score does not change. Adding a
// position vector instead, the older way, gives a score that changes when both are moved.
//
// Only the position arithmetic is shown: the query and key vectors are given, no model computes them.
import { fmath, type PlaneSpec, type TracedGrid, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

const QUERY_AT = 0; // the first columns of the scores table; the score is in the last
const KEY_AT = 1;
const DISTANCE = 2;

/** The value to three decimal places, so that scores that differ only in the last bits read the same. */
function rounded(value: number): number {
  return Math.floor(value * 1000.0 + 0.5) / 1000.0;
}

/** The vector turned anticlockwise by `angle`. */
function rotate(v: number[], angle: number): number[] {
  const c = fmath.cos(angle);
  const s = fmath.sin(angle);
  return [v[0] * c - v[1] * s, v[0] * s + v[1] * c];
}

/** Rotary encoding: turn the vector by position * theta. */
function rotary(v: number[], position: number, theta: number): number[] {
  return rotate(v, position * theta);
}

/** Absolute encoding: add the position's own vector, (cos, sin) of position * theta. */
function additive(v: number[], position: number, theta: number): number[] {
  return [v[0] + fmath.cos(position * theta), v[1] + fmath.sin(position * theta)];
}

function encode(v: number[], position: number, theta: number, mode: string): number[] {
  return mode === 'rotary' ? rotary(v, position, theta) : additive(v, position, theta);
}

interface Pair {
  query: number[];
  key: number[];
  theta: number;
}

/** The attention score of a query at position m with a key at position n: the dot products of
 * the encoded pairs, added up. */
function score(pairs: Pair[], m: number, n: number, mode: string): number {
  let total = 0.0;
  for (const pair of pairs) {
    const q = encode(pair.query, m, pair.theta, mode);
    const k = encode(pair.key, n, pair.theta, mode);
    total += q[0] * k[0] + q[1] * k[1];
  }
  return total;
}

/** Score every case, showing each pair's query and key where the encoding puts them. */
function compare(
  pairs: Pair[],
  cases: number[][],
  mode: string,
  planes: TracedPlane[],
  table: TracedGrid,
  chart: TracedPlot,
): number[] {
  const dots: [number, number][] = [];
  for (let p = 0; p < pairs.length; p++) {
    const q = planes[p].add(pairs[p].query[0], pairs[p].query[1], 'q', 'diamond');
    const k = planes[p].add(pairs[p].key[0], pairs[p].key[1], 'k');
    dots.push([q, k]);
  }
  const last = table.cols() - 1; // the column of the score
  const scores: number[] = [];
  for (let i = 0; i < cases.length; i++) {
    const m = cases[i][0];
    const n = cases[i][1];
    const row = table.addRow(String(i + 1));
    table.set(row, QUERY_AT, m);
    table.set(row, KEY_AT, n);
    table.set(row, DISTANCE, n - m);
    for (let p = 0; p < pairs.length; p++) {
      const q = encode(pairs[p].query, m, pairs[p].theta, mode);
      const k = encode(pairs[p].key, n, pairs[p].theta, mode);
      planes[p].move(dots[p][0], q[0], q[1]);
      planes[p].path('query', [[0.0, 0.0], [q[0], q[1]]], false, 'pivot');
      planes[p].move(dots[p][1], k[0], k[1]);
      planes[p].path('key', [[0.0, 0.0], [k[0], k[1]]], false, 'tree');
      planes[p].pair(dots[p][0], dots[p][1]);
      if (pairs.length > 1) {
        table.setReal(row, DISTANCE + 1 + p, rounded(q[0] * k[0] + q[1] * k[1]));
      }
    }
    const value = rounded(score(pairs, m, n, mode));
    scores.push(value);
    table.setReal(row, last, value);
    // Does this case score the same as an earlier one with the same distance between the positions?
    for (let j = 0; j < i; j++) {
      if (cases[j][1] - cases[j][0] === n - m) {
        table.mark(row, last, scores[j] === value ? 'done' : 'rejected');
        break;
      }
    }
    chart.add('score', i + 1, value);
  }
  return scores;
}

interface Input {
  mode: string;
  plane: PlaneSpec;
  pairs: Pair[];
  cases: number[][];
}

export function run(input: Input, t: Tracer): void {
  t.legend('pivot', 'Query');
  t.legend('tree', 'Key');
  t.legend('done', 'Same distance, same score');
  t.legend('rejected', 'Same distance, different score');
  const pairs = input.pairs;
  const mode = input.mode;
  const planes: TracedPlane[] = [];
  const columns = ['query at', 'key at', 'distance'];
  for (let p = 0; p < pairs.length; p++) {
    planes.push(t.plane(pairs.length > 1 ? 'pair ' + String(p + 1) : 'vectors', input.plane));
    if (pairs.length > 1) {
      columns.push('pair ' + String(p + 1));
    }
  }
  columns.push('score');
  const table = t.table('scores', [], columns);
  const chart = t.plot('score of each case', ['score'], 'case', 'score');
  t.set('encoding', mode);
  compare(pairs, input.cases, mode, planes, table, chart);
}

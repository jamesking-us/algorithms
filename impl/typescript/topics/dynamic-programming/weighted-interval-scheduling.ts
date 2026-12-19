// Weighted interval scheduling: the most valuable set of jobs of which no two overlap.
import type { TracedPlane, Tracer } from '#algoviz';

const FROM = 0; // the columns of the table
const TO = 1;
const VALUE = 2;
const BEFORE = 3;
const BEST = 4;

/** Jobs are named A, B, C, ... in input order. */
function name(k: number): string {
  return String.fromCharCode('A'.charCodeAt(0) + k);
}

/** Draw the job in table row `row` as a bar from its start to its finish, row 1 at the top. */
function draw(timeline: TracedPlane, order: number[], row: number, n: number, start: number, finish: number, state: string | null): void {
  const y = n + 1 - row;
  timeline.path(name(order[row - 1]), [[start, y], [finish, y]], false, state);
}

/**
 * Return the indices of a set of jobs of greatest total value of which no two overlap.
 *
 * There is at least one job, and every job finishes after it starts. One may start at the
 * moment another finishes.
 */
export function schedule(starts: number[], finishes: number[], values: number[], t: Tracer): number[] {
  const n = starts.length;
  const order = [...starts.keys()].sort((x, y) => finishes[x] - finishes[y]); // earliest finish first; ties stay in input order
  const jobs = t.table('jobs', ['none', ...order.map(name)], ['from', 'to', 'value', 'p', 'best']);
  const timeline = t.plane('timeline', { x_min: 0, x_max: Math.max(...finishes), y_min: 0, y_max: n + 1, x_label: 'time' });
  for (let row = 1; row <= n; row++) {
    const k = order[row - 1];
    jobs.set(row, FROM, starts[k]);
    jobs.set(row, TO, finishes[k]);
    jobs.set(row, VALUE, values[k]);
    timeline.add(starts[k], n + 1 - row, name(k));
    draw(timeline, order, row, n, starts[k], finishes[k], null);
  }
  jobs.set(0, BEST, 0); // no jobs at all are worth nothing

  for (let j = 1; j <= n; j++) {
    const start = jobs.get(j, FROM);
    draw(timeline, order, j, n, start, jobs.value(j, TO), 'active');
    timeline.path('start', [[start, 0.0], [start, n + 1]], false, 'pivot');
    // p(j): the last row whose job is over by the time job j starts. The "to" column is sorted.
    let p = 0;
    let lo = 1;
    let hi = j - 1;
    while (lo <= hi) {
      const mid = Math.floor((lo + hi) / 2);
      if (jobs.get(mid, TO) <= start) {
        p = mid;
        lo = mid + 1;
      } else {
        hi = mid - 1;
      }
    }
    jobs.set(j, BEFORE, p);
    const value = jobs.get(j, VALUE);
    const withJ = jobs.get(p, BEST); // job j, then the best of rows 1..p
    const withoutJ = jobs.get(j - 1, BEST); // the best of rows 1..j-1
    jobs.set(j, BEST, Math.max(value + withJ, withoutJ));
    draw(timeline, order, j, n, start, jobs.value(j, TO), null);
  }
  timeline.path('start', []);
  t.set('best', jobs.value(n, BEST));

  // Walk back from the last row. Take job j if it is worth taking, then jump to p(j).
  const chosen: number[] = [];
  let j = n;
  while (j > 0) {
    const p = jobs.value(j, BEFORE);
    if (jobs.value(j, VALUE) + jobs.value(p, BEST) >= jobs.value(j - 1, BEST)) {
      chosen.push(order[j - 1]);
      jobs.mark(j, BEST, 'path');
      draw(timeline, order, j, n, jobs.value(j, FROM), jobs.value(j, TO), 'path');
      for (let k = j - 1; k > p; k--) { // rows p+1..j-1 all overlap job j
        jobs.mark(k, BEST, 'rejected');
        draw(timeline, order, k, n, jobs.value(k, FROM), jobs.value(k, TO), 'rejected');
      }
      j = p;
    } else {
      jobs.mark(j, BEST, 'rejected');
      draw(timeline, order, j, n, jobs.value(j, FROM), jobs.value(j, TO), 'rejected');
      j--;
    }
  }
  chosen.reverse();
  return chosen;
}

export function run(input: { starts: number[]; finishes: number[]; values: number[] }, t: Tracer): void {
  schedule(input.starts, input.finishes, input.values, t);
}

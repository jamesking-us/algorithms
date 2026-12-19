// Dynamic time warping: how alike two series are when either may run faster or slower in places.
import type { Tracer } from '#algoviz';

/**
 * Match every sample of a with one or more samples of b, and the other way round, keeping both
 * in order, so that the total of |a[i] - b[j]| over the matched pairs is as small as possible.
 * Return the matched pairs [i, j] from first to last. Both series have at least one sample.
 */
export function dynamicTimeWarping(a: number[], b: number[], t: Tracer): [number, number][] {
  const n = a.length;
  const m = b.length;
  // Draw a above b: x is the time, y the value, and a is lifted clear of b.
  const high = Math.max(Math.max(...a), Math.max(...b));
  const lift = high + 2;
  const series = t.plane('series', { x_min: 0, x_max: Math.max(n, m, 2) - 1, y_min: 0, y_max: lift + high + 1, x_label: 'time' });
  for (let i = 0; i < n; i++) {
    series.add(i, a[i] + lift, i === 0 ? 'a' : null);
  }
  series.path('a', a.map((v, i) => [i, v + lift]));
  for (let j = 0; j < m; j++) {
    series.add(j, b[j], j === 0 ? 'b' : null);
  }
  series.path('b', b.map((v, j) => [j, v]));

  // cost[i][j]: the cheapest warping of a[0..i] against b[0..j].
  const cost = t.table('cost', a.map((v) => String(v)), b.map((v) => String(v)));
  for (let i = 0; i < n; i++) {
    for (let j = 0; j < m; j++) {
      const apart = Math.abs(a[i] - b[j]);
      if (i === 0 && j === 0) {
        cost.set(i, j, apart);
      } else if (i === 0) {
        const left = cost.get(i, j - 1); // b runs on while a waits at its first sample
        cost.set(i, j, apart + left);
      } else if (j === 0) {
        const above = cost.get(i - 1, j);
        cost.set(i, j, apart + above);
      } else {
        const diagonal = cost.get(i - 1, j - 1); // both move on
        const above = cost.get(i - 1, j); // a moves on, b waits
        const left = cost.get(i, j - 1); // b moves on, a waits
        cost.set(i, j, apart + Math.min(diagonal, above, left));
      }
    }
  }
  t.set('distance', cost.value(n - 1, m - 1));

  // Walk back from the corner along the cheapest steps, and join each matched pair in the picture.
  const pairs: [number, number][] = [];
  let i = n - 1;
  let j = m - 1;
  while (true) {
    cost.mark(i, j, 'path');
    series.path(`a${i}-b${j}`, [[i, a[i] + lift], [j, b[j]]], false, 'path');
    pairs.push([i, j]);
    if (i === 0 && j === 0) {
      break;
    }
    if (i === 0) {
      j--;
    } else if (j === 0) {
      i--;
    } else {
      const diagonal = cost.value(i - 1, j - 1);
      const above = cost.value(i - 1, j);
      const left = cost.value(i, j - 1);
      if (diagonal <= above && diagonal <= left) {
        i--;
        j--;
      } else if (above <= left) {
        i--;
      } else {
        j--;
      }
    }
  }
  pairs.reverse();
  return pairs;
}

export function run(input: { a: number[]; b: number[] }, t: Tracer): void {
  dynamicTimeWarping(input.a, input.b, t);
}

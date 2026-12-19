// Integer partitions: count the ways to write n as a sum with the p(n, k) table, then list them, largest parts first.
import type { TracedGrid, TracedStack, Tracer } from '#algoviz';

/** Fill p(m, k), the number of partitions of m into parts no larger than k, for k <= m <= n. */
function countPartitions(p: TracedGrid, n: number): number {
  p.set(0, 0, 1); // zero has one partition: the empty sum
  for (let m = 1; m < n + 1; m++) {
    p.set(m, 0, 0); // a positive number cannot be made from no parts
    for (let k = 1; k < m + 1; k++) {
      // Either no part is as large as k, or one part is k and the rest is a partition of m - k.
      const without = p.get(m, k - 1);
      const rest = m - k;
      const withK = p.get(rest, Math.min(k, rest));
      p.set(m, k, without + withK);
    }
  }
  p.mark(n, n, 'path');
  return p.value(n, n);
}

/** Every way to finish the partition in `picked`: parts summing to `rest`, none larger than `largest`. */
function generate(
  p: TracedGrid,
  t: Tracer,
  parts: TracedStack<number>,
  picked: number[],
  rest: number,
  largest: number,
  found: number[][],
): void {
  t.enter('partitions', { rest, largest });
  p.get(rest, largest); // how many partitions this call will list
  if (rest === 0) {
    found.push([...picked]);
    t.set('partitions listed', found.length);
    t.set('latest', picked.map((part) => String(part)).join(' + '));
  }
  for (let part = largest; part > 0; part--) {
    // Try the biggest next part first: that gives reverse lexicographic order.
    picked.push(part);
    parts.push(part);
    const remaining = rest - part;
    generate(p, t, parts, picked, remaining, Math.min(part, remaining), found);
    picked.pop();
    parts.pop();
  }
  t.exit();
}

/** Return every partition of n, each as its parts from largest to smallest, in reverse lexicographic order. */
export function integerPartitions(t: Tracer, n: number): number[][] {
  const rows: string[] = [];
  const cols: string[] = [];
  for (let m = 0; m < n + 1; m++) {
    rows.push(`m=${m}`);
  }
  for (let k = 0; k < n + 1; k++) {
    cols.push(`k=${k}`);
  }
  const p = t.table('counts', rows, cols); // counts[m][k] is p(m, k)
  t.legend('path', 'p(n): the number of partitions');
  countPartitions(p, n);
  const parts = t.stack('parts');
  const found: number[][] = [];
  generate(p, t, parts, [], n, n, found);
  return found;
}

export function run(input: { n: number }, t: Tracer): void {
  integerPartitions(t, input.n);
}

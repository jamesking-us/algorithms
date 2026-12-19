// Counting sort: sort small non-negative integers without comparing them.
import type { TracedArray, Tracer } from '#algoviz';

/** Sort a, whose values must all be integers in 0..k. */
export function countingSort(a: TracedArray, t: Tracer, k: number): void {
  const n = a.size();
  const count = t.array('count', new Array<number>(k + 1).fill(0));
  const output = t.array('output', new Array<number>(n).fill(0));

  t.note('Count how many times each value occurs');
  for (let i = 0; i < n; i++) {
    const v = a.get(i);
    count.set(v, count.get(v) + 1);
  }

  t.note("Turn each count into the position where that value's block starts");
  let start = 0;
  for (let v = 0; v <= k; v++) {
    const occurrences = count.get(v);
    count.set(v, start);
    start += occurrences;
  }

  t.note('Place each value at the next free position of its block');
  for (let i = 0; i < n; i++) {
    const v = a.get(i);
    const position = count.get(v);
    output.set(position, v);
    output.mark(position, 'done');
    count.set(v, position + 1);
  }

  t.note('Copy the sorted values back');
  for (let i = 0; i < n; i++) {
    a.set(i, output.get(i));
    a.mark(i, 'done');
  }
}

export function run(input: { values: number[] }, t: Tracer): void {
  const values = input.values;
  countingSort(t.array('a', values), t, values.length > 0 ? Math.max(...values) : 0);
}

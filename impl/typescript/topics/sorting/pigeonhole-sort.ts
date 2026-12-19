// Pigeonhole sort: one hole for every value in the range, each value dropped into its own hole, then the holes emptied in order.
import type { TracedArray, Tracer } from '#algoviz';

export function pigeonholeSort(a: TracedArray, t: Tracer): void {
  const n = a.size();
  if (n === 0) {
    return;
  }
  t.note('Find the smallest and largest values: the range decides how many holes there are');
  let smallest = a.get(0);
  let largest = smallest;
  for (let i = 1; i < n; i++) {
    const v = a.get(i);
    smallest = Math.min(smallest, v);
    largest = Math.max(largest, v);
  }
  t.set('min', smallest);
  t.set('max', largest);
  // Hole h is for the value smallest + h, and is headed by that value.
  const labels: string[] = [];
  for (let h = 0; h < largest - smallest + 1; h++) {
    labels.push(String(smallest + h));
  }
  const holes = t.buckets('holes', largest - smallest + 1, labels);

  t.note('Drop each value into its hole');
  for (let i = 0; i < n; i++) {
    const v = a.get(i);
    const h = v - smallest;
    t.set('hole', h);
    holes.put(h, v);
  }
  t.set('hole', null);

  t.note('Visit the holes in order and take the values out, first in first out');
  let k = 0;
  for (let h = 0; h < holes.count(); h++) {
    holes.probe(h);
    while (holes.size(h) > 0) {
      const v = holes.peekKey(h, 0);
      holes.remove(h, 0);
      a.set(k, v);
      a.mark(k, 'done');
      k++;
    }
  }
}

export function run(input: { values: number[] }, t: Tracer): void {
  pigeonholeSort(t.array('a', input.values), t);
}

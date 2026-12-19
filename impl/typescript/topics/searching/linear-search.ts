// Linear search: look at every element in turn until the target turns up.
import type { TracedArray, Tracer } from '#algoviz';

/** Return the index of the first element equal to target, or -1 if there is none. */
export function linearSearch(a: TracedArray, t: Tracer, target: number): number {
  t.set('target', target);
  for (let i = 0; i < a.size(); i++) {
    a.pointer('i', i);
    if (a.get(i) === target) {
      a.mark(i, 'path');
      return i;
    }
    a.mark(i, 'rejected');
  }
  a.pointer('i', -1);
  t.note('Every element was checked: the target is not in the array');
  return -1;
}

export function run(input: { values: number[]; target: number }, t: Tracer): void {
  linearSearch(t.array('a', input.values), t, input.target);
}

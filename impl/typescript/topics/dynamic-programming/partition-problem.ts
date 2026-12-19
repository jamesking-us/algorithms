// Partition problem: split the numbers into two groups with equal sums, by subset sum to half the total.
import type { TracedArray, TracedList, Tracer } from '#algoviz';

/** Put every value in `first` or `second` so that both add up to the same. Return false if that cannot be done. */
export function partition(values: TracedArray, first: TracedList<number>, second: TracedList<number>, t: Tracer): boolean {
  const n = values.size();
  let total = 0;
  for (let i = 0; i < n; i++) {
    total += values.get(i);
  }
  t.set('total', total);
  if (total % 2 === 1) {
    t.note(`The total ${total} is odd: no two groups of whole numbers can have equal sums`);
    return false;
  }
  const half = Math.floor(total / 2);
  t.set('half', half);

  // reach[i][s] is 1 if some of the first i values add up to exactly s.
  const rowLabels = ['none'];
  for (let i = 0; i < n; i++) {
    rowLabels.push(String(values.peek(i)));
  }
  const colLabels: string[] = [];
  for (let s = 0; s <= half; s++) {
    colLabels.push(String(s));
  }
  const reach = t.table('reach', rowLabels, colLabels);
  reach.set(0, 0, 1); // no values add up to 0
  for (let s = 1; s <= half; s++) {
    reach.set(0, s, 0);
  }
  for (let i = 1; i <= n; i++) {
    const value = values.peek(i - 1);
    values.pointer('i', i - 1);
    for (let s = 0; s <= half; s++) {
      let reachable = reach.get(i - 1, s); // leave the value out
      if (reachable === 0 && value <= s) {
        reachable = reach.get(i - 1, s - value); // put the value in
      }
      reach.set(i, s, reachable);
    }
  }
  values.pointer('i', -1);

  if (reach.value(n, half) === 0) {
    t.note(`No group of the values adds up to ${half}`);
    return false;
  }

  // Walk back from the corner. Where the cell above also holds 1, the value was not needed.
  let s = half;
  for (let i = n; i > 0; i--) {
    if (reach.value(i - 1, s) === 1) {
      reach.mark(i, s, 'visited');
      values.mark(i - 1, 'visited');
      second.append(values.peek(i - 1));
    } else {
      reach.mark(i, s, 'path');
      values.mark(i - 1, 'path');
      first.append(values.peek(i - 1));
      s -= values.peek(i - 1);
    }
  }
  return true;
}

export function run(input: { values: number[] }, t: Tracer): void {
  const values = t.array('values', input.values);
  const first = t.list('first group');
  const second = t.list('second group');
  partition(values, first, second, t);
}

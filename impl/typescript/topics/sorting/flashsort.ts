// Flashsort: guess each value's class from where it lies between the minimum and maximum, move every value
// into its class's block by following cycles, then finish with insertion sort.
import type { TracedArray, TracedGrid, Tracer } from '#algoviz';

/**
 * Sort a into rising order with m = classes.cols() classes. Row 0 of `classes` counts the values in
 * each class; row 1 then holds the end of each class's block, which moves down as the block fills.
 */
export function flashsort(a: TracedArray, classes: TracedGrid, t: Tracer): void {
  const n = a.size();
  const m = classes.cols();
  if (n < 2) {
    return;
  }
  // 1. Find the smallest and the largest value.
  let loAt = 0;
  let hiAt = 0;
  a.pointer('min', 0);
  a.pointer('max', 0);
  for (let i = 1; i < n; i++) {
    if (a.less(i, loAt)) {
      loAt = i;
      a.pointer('min', i);
    }
    if (a.less(hiAt, i)) {
      hiAt = i;
      a.pointer('max', i);
    }
  }
  const low = a.get(loAt);
  const high = a.get(hiAt);
  a.pointer('min', -1);
  a.pointer('max', -1);
  if (low === high) {
    t.note('Every value is the same: nothing to do');
    return;
  }

  const klass = (value: number): number =>
    // Linear interpolation: the minimum is in class 0, the maximum in class m - 1.
    Math.floor(((m - 1) * (value - low)) / (high - low));

  // 2. Count the values in each class.
  t.note(`Class of v = ${m - 1} * (v - ${low}) / (${high} - ${low}), rounded down`);
  for (let k = 0; k < m; k++) {
    classes.set(0, k, 0);
  }
  for (let i = 0; i < n; i++) {
    const value = a.get(i);
    const k = klass(value);
    const count = classes.get(0, k);
    classes.set(0, k, count + 1);
  }
  // 3. Prefix sums: the block for class k ends just before position end[k].
  t.note("Add up the counts: each class's block ends where the next one begins");
  let total = 0;
  for (let k = 0; k < m; k++) {
    const count = classes.get(0, k);
    total += count;
    classes.set(1, k, total);
  }
  // 4. Permute in cycles. Take a value, drop it at the top of its class's block, pick up what was there,
  //    and carry on until the cycle comes back to where it started.
  t.note("Move each value into its class's block, carrying the value it displaces onwards");
  a.swap(0, hiAt); // the maximum goes first, so the first cycle starts from a value of class m - 1
  let moves = 0;
  let start = 0;
  let k = m - 1;
  while (moves < n - 1) {
    // A position at or past the end of its value's block has been filled already: move on to one that is not.
    while (start > classes.value(1, k) - 1) {
      start++;
      k = klass(a.get(start));
    }
    a.pointer('cycle', start);
    let flash = a.get(start);
    while (start !== classes.value(1, k)) {
      t.set('carrying', flash);
      k = klass(flash);
      const slot = classes.get(1, k) - 1;
      classes.set(1, k, slot);
      a.pointer('slot', slot);
      const held = a.get(slot);
      a.set(slot, flash);
      flash = held;
      moves++;
    }
    t.set('carrying', null); // the cycle closed: the value left in hand was the one it started from
    a.pointer('slot', -1);
  }
  a.pointer('cycle', -1);
  // 5. Each value is now in its class's block; insertion sort puts each block in order.
  t.note("Every value is in its class's block: insertion sort finishes the job");
  for (let i = 1; i < n; i++) {
    a.range('insertion sort', 0, i);
    let j = i;
    while (j > 0 && a.less(j, j - 1)) {
      a.swap(j - 1, j);
      j--;
    }
  }
  a.range('insertion sort', 0, -1);
  for (let i = 0; i < n; i++) {
    a.mark(i, 'done');
  }
}

export function run(input: { values: number[]; classes: number }, t: Tracer): void {
  const m = input.classes;
  const a = t.array('a', input.values);
  const classes = t.table('classes', ['count', 'end'], Array.from({ length: m }, (_, k) => String(k)));
  flashsort(a, classes, t);
}

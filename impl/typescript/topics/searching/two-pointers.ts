// Two pointers: find two values in a sorted array that add up to a target.
import type { TracedArray, Tracer } from '#algoviz';

/**
 * Return indices [left, right], left < right, with a[left] + a[right] == target.
 *
 * The array must be sorted. Returns [-1, -1] if no such pair exists.
 */
export function pairWithSum(a: TracedArray, t: Tracer, target: number): [number, number] {
  t.set('target', target);
  let left = 0;
  let right = a.size() - 1;
  a.pointer('left', left);
  a.pointer('right', right);
  while (left < right) {
    let total = a.get(left);
    total += a.get(right);
    t.set('sum', total);
    if (total === target) {
      a.mark(left, 'path');
      a.mark(right, 'path');
      return [left, right];
    }
    if (total < target) {
      a.mark(left, 'rejected'); // too small even with the largest value left
      left++;
      a.pointer('left', left);
    } else {
      a.mark(right, 'rejected'); // too large even with the smallest value left
      right--;
      a.pointer('right', right);
    }
  }
  t.note('The pointers met: no two values add up to the target');
  return [-1, -1];
}

export function run(input: { values: number[]; target: number }, t: Tracer): void {
  pairWithSum(t.array('a', input.values), t, input.target);
}

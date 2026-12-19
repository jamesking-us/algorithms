// Smoothsort: heapsort over a row of Leonardo heaps; an input already in order takes only O(n).
import type { TracedArray, Tracer } from '#algoviz';

// Leonardo numbers: L(0) = L(1) = 1, L(k) = L(k-1) + L(k-2) + 1. A heap of order k holds L(k) values.
const LEONARDO = [1, 1];
while (LEONARDO[LEONARDO.length - 1] < 1 << 30) {
  LEONARDO.push(LEONARDO[LEONARDO.length - 1] + LEONARDO[LEONARDO.length - 2] + 1);
}

export function smoothsort(a: TracedArray, t: Tracer): void {
  const n = a.size();
  // The array is a row of heaps, left to right, of strictly decreasing orders (except that the
  // last two may be orders 1 and 0). A heap of order k >= 2 is its root, at its right end, over a
  // heap of order k-1 (on the left) and a heap of order k-2 (just before the root).
  const orders: number[] = [];
  const shown = new Ranges();
  t.note('Grow: add each value as a new heap, or as the root over the last two heaps');
  for (let end = 0; end < n; end++) {
    if (orders.length >= 2 && orders[orders.length - 2] === orders[orders.length - 1] + 1) {
      const k = orders.pop()!;
      orders[orders.length - 1] = k + 2; // the two last heaps and the new value make one heap
    } else if (orders.length > 0 && orders[orders.length - 1] === 1) {
      orders.push(0);
    } else {
      orders.push(1);
    }
    shown.update(a, orders, end);
    rectify(a, orders, orders.length - 1, end);
  }
  t.note('Shrink: the largest root is at the end; take it off and expose its two subheaps');
  for (let end = n - 1; end >= 0; end--) {
    const k = orders.pop()!;
    a.mark(end, 'done');
    if (k >= 2) {
      orders.push(k - 1);
      orders.push(k - 2);
      shown.update(a, orders, end - 1);
      rectify(a, orders, orders.length - 2, end - 1 - LEONARDO[k - 2]);
      rectify(a, orders, orders.length - 1, end - 1);
    } else {
      shown.update(a, orders, end - 1);
    }
  }
}

/**
 * Heap h (root at `root`) has a new root. Move it left along the roots until the roots
 * increase from left to right, then let it sink into the heap where it stops.
 */
function rectify(a: TracedArray, orders: number[], h: number, root: number): void {
  while (h > 0) {
    const previous = root - LEONARDO[orders[h]]; // the root of the heap to the left
    const k = orders[h];
    let largest = root; // the largest of this root and its two children
    if (k >= 2) {
      const right = root - 1;
      const left = right - LEONARDO[k - 2];
      if (a.less(largest, left)) {
        largest = left;
      }
      if (a.less(largest, right)) {
        largest = right;
      }
    }
    if (!a.less(largest, previous)) {
      break;
    }
    a.swap(previous, root);
    root = previous;
    h--;
  }
  siftDown(a, root, orders[h]);
}

/** Let a[root] sink into its heap of order k until neither child is larger. */
function siftDown(a: TracedArray, root: number, k: number): void {
  while (k >= 2) {
    const right = root - 1;
    const left = right - LEONARDO[k - 2];
    let child = left;
    let childOrder = k - 1;
    if (a.less(left, right)) {
      child = right;
      childOrder = k - 2;
    }
    if (!a.less(root, child)) {
      break;
    }
    a.swap(root, child);
    root = child;
    k = childOrder;
  }
}

/** The brackets under the array, one per heap, named by the heap's order: L3 holds 5 values. */
class Ranges {
  private lo: number[] = new Array<number>(LEONARDO.length).fill(-1);
  private hi: number[] = new Array<number>(LEONARDO.length).fill(-1);

  /** Show the heaps `orders` laid out so that the last one ends at `end`. Only changes are recorded. */
  update(a: TracedArray, orders: number[], end: number): void {
    const lo = new Array<number>(LEONARDO.length).fill(-1);
    const hi = new Array<number>(LEONARDO.length).fill(-1);
    let start = end + 1;
    for (let i = orders.length - 1; i >= 0; i--) {
      const k = orders[i];
      hi[k] = start - 1;
      start -= LEONARDO[k];
      lo[k] = start;
    }
    for (let k = 0; k < LEONARDO.length; k++) { // first remove the brackets of heaps that are gone
      if (this.hi[k] >= 0 && hi[k] < 0) {
        a.range(`L${k}`, 0, -1);
      }
    }
    for (const k of orders) { // then draw new or moved ones, left to right
      if (lo[k] !== this.lo[k] || hi[k] !== this.hi[k]) {
        a.range(`L${k}`, lo[k], hi[k]);
      }
    }
    this.lo = lo;
    this.hi = hi;
  }
}

export function run(input: { values: number[] }, t: Tracer): void {
  smoothsort(t.array('a', input.values), t);
}

// Counting inversions: merge sort that also counts the pairs it finds out of order.
import type { TracedArray, Tracer } from '#algoviz';

/** Sorts an array by merge sort, adding up the inversions each merge uncovers. */
class InversionCounter {
  private readonly a: TracedArray;
  readonly aux: TracedArray; // scratch space: each merge overwrites the part it uses
  private readonly t: Tracer;
  total = 0; // inversions found so far

  constructor(a: TracedArray, t: Tracer) {
    this.a = a;
    this.aux = t.array('aux', a.toArray());
    this.t = t;
  }

  /** Sort a[lo..hi], counting the inversions inside it. */
  sort(lo: number, hi: number): void {
    this.t.enter('sort', { lo, hi });
    if (lo < hi) {
      const mid = Math.floor((lo + hi) / 2);
      this.sort(lo, mid);
      this.sort(mid + 1, hi);
      this.merge(lo, mid, hi);
    }
    this.t.exit();
  }

  /** Merge the sorted runs a[lo..mid] and a[mid+1..hi], counting the pairs split between them that are out of order. */
  merge(lo: number, mid: number, hi: number): void {
    const a = this.a;
    const aux = this.aux;
    const t = this.t;
    a.range('subarray', lo, hi);
    aux.range('left run', lo, mid);
    aux.range('right run', mid + 1, hi);
    for (let k = lo; k < hi + 1; k++) {
      aux.set(k, a.get(k));
    }
    let i = lo;
    let j = mid + 1;
    const before = this.total;
    for (let k = lo; k < hi + 1; k++) {
      if (i > mid || (j <= hi && aux.less(j, i))) {
        if (i <= mid) {
          // The right value is smaller than every value still waiting in the left run.
          // It stood behind each of them, so each one makes an inversion with it.
          aux.range('greater and before it', i, mid);
          this.total += mid - i + 1;
          t.set('inversions', this.total);
        }
        a.set(k, aux.get(j));
        j += 1;
      } else {
        a.set(k, aux.get(i));
        i += 1;
      }
    }
    if (this.total > before) {
      aux.range('greater and before it', 0, -1);
    }
  }
}

/** Sort a and return the number of pairs i < j with a[i] > a[j] it had before. */
export function countInversions(a: TracedArray, t: Tracer): number {
  const counter = new InversionCounter(a, t);
  t.set('inversions', 0);
  counter.sort(0, a.size() - 1);
  a.range('subarray', 0, -1);
  counter.aux.range('left run', 0, -1);
  counter.aux.range('right run', 0, -1);
  return counter.total;
}

export function run(input: { values: number[] }, t: Tracer): void {
  countInversions(t.array('values', input.values), t);
}

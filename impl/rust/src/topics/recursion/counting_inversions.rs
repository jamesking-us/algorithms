//! Counting inversions: merge sort that also counts the pairs it finds out of order.

use algoviz::prelude::*;

/// Sorts an array by merge sort, adding up the inversions each merge uncovers.
struct InversionCounter<'a> {
    a: &'a mut TracedArray,
    aux: TracedArray, // scratch space: each merge overwrites the part it uses
    t: &'a Tracer,
    total: i64, // inversions found so far
}

impl<'a> InversionCounter<'a> {
    fn new(a: &'a mut TracedArray, t: &'a Tracer) -> InversionCounter<'a> {
        let aux = t.array("aux", a.to_vec());
        InversionCounter { a, aux, t, total: 0 }
    }

    /// Sort a[lo..hi], counting the inversions inside it.
    fn sort(&mut self, lo: i64, hi: i64) {
        self.t.enter("sort", &[("lo", lo.into()), ("hi", hi.into())]);
        if lo < hi {
            let mid = (lo + hi) / 2;
            self.sort(lo, mid);
            self.sort(mid + 1, hi);
            self.merge(lo, mid, hi);
        }
        self.t.exit();
    }

    /// Merge the sorted runs a[lo..mid] and a[mid+1..hi], counting the pairs split between them that are out of order.
    fn merge(&mut self, lo: i64, mid: i64, hi: i64) {
        self.a.range("subarray", lo, hi);
        self.aux.range("left run", lo, mid);
        self.aux.range("right run", mid + 1, hi);
        for k in lo..=hi {
            let value = self.a.get(k);
            self.aux.set(k, value);
        }
        let mut i = lo;
        let mut j = mid + 1;
        let before = self.total;
        for k in lo..=hi {
            if i > mid || (j <= hi && self.aux.less(j, i)) {
                if i <= mid {
                    // The right value is smaller than every value still waiting in the left run.
                    // It stood behind each of them, so each one makes an inversion with it.
                    self.aux.range("greater and before it", i, mid);
                    self.total += mid - i + 1;
                    self.t.set("inversions", self.total);
                }
                let value = self.aux.get(j);
                self.a.set(k, value);
                j += 1;
            } else {
                let value = self.aux.get(i);
                self.a.set(k, value);
                i += 1;
            }
        }
        if self.total > before {
            self.aux.range("greater and before it", 0, -1);
        }
    }
}

/// Sort a and return the number of pairs i < j with a[i] > a[j] it had before.
fn count_inversions(a: &mut TracedArray, t: &Tracer) -> i64 {
    let size = a.size() as i64;
    let mut counter = InversionCounter::new(a, t);
    t.set("inversions", 0);
    counter.sort(0, size - 1);
    counter.a.range("subarray", 0, -1);
    counter.aux.range("left run", 0, -1);
    counter.aux.range("right run", 0, -1);
    counter.total
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("values", input["values"].as_i64_vec());
    count_inversions(&mut a, t);
}

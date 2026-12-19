//! Smoothsort: heapsort over a row of Leonardo heaps; an input already in order takes only O(n).

use std::sync::LazyLock;

use algoviz::prelude::*;

/// Leonardo numbers: L(0) = L(1) = 1, L(k) = L(k-1) + L(k-2) + 1. A heap of order k holds L(k) values.
fn leonardo_numbers() -> Vec<i64> {
    let mut l = vec![1, 1];
    while *l.last().unwrap() < (1 << 30) {
        l.push(l[l.len() - 1] + l[l.len() - 2] + 1);
    }
    l
}

static LEONARDO: LazyLock<Vec<i64>> = LazyLock::new(leonardo_numbers);

/// Let a[root] sink into its heap of order k until neither child is larger.
fn sift_down(a: &mut TracedArray, mut root: i64, mut k: usize) {
    while k >= 2 {
        let right = root - 1;
        let left = right - LEONARDO[k - 2];
        let mut child = left;
        let mut child_order = k - 1;
        if a.less(left, right) {
            child = right;
            child_order = k - 2;
        }
        if !a.less(root, child) {
            break;
        }
        a.swap(root, child);
        root = child;
        k = child_order;
    }
}

/// Heap h (root at `root`) has a new root. Move it left along the roots until the roots
/// increase from left to right, then let it sink into the heap where it stops.
fn rectify(a: &mut TracedArray, orders: &[usize], mut h: usize, mut root: i64) {
    while h > 0 {
        let previous = root - LEONARDO[orders[h]]; // the root of the heap to the left
        let k = orders[h];
        let mut largest = root; // the largest of this root and its two children
        if k >= 2 {
            let right = root - 1;
            let left = right - LEONARDO[k - 2];
            if a.less(largest, left) {
                largest = left;
            }
            if a.less(largest, right) {
                largest = right;
            }
        }
        if !a.less(largest, previous) {
            break;
        }
        a.swap(previous, root);
        root = previous;
        h -= 1;
    }
    sift_down(a, root, orders[h]);
}

/// The brackets under the array, one per heap, named by the heap's order: L3 holds 5 values.
struct Ranges {
    lo: Vec<i64>,
    hi: Vec<i64>,
}

impl Ranges {
    fn new() -> Ranges {
        Ranges { lo: vec![-1; LEONARDO.len()], hi: vec![-1; LEONARDO.len()] }
    }

    /// Show the heaps `orders` laid out so that the last one ends at `end`. Only changes are recorded.
    fn update(&mut self, a: &TracedArray, orders: &[usize], end: i64) {
        let mut lo = vec![-1; LEONARDO.len()];
        let mut hi = vec![-1; LEONARDO.len()];
        let mut start = end + 1;
        for &k in orders.iter().rev() {
            hi[k] = start - 1;
            start -= LEONARDO[k];
            lo[k] = start;
        }
        for k in 0..LEONARDO.len() {
            // first remove the brackets of heaps that are gone
            if self.hi[k] >= 0 && hi[k] < 0 {
                a.range(&format!("L{k}"), 0, -1);
            }
        }
        for &k in orders {
            // then draw new or moved ones, left to right
            if lo[k] != self.lo[k] || hi[k] != self.hi[k] {
                a.range(&format!("L{k}"), lo[k], hi[k]);
            }
        }
        self.lo = lo;
        self.hi = hi;
    }
}

fn smoothsort(a: &mut TracedArray, t: &Tracer) {
    let n = a.size() as i64;
    // The array is a row of heaps, left to right, of strictly decreasing orders (except that the
    // last two may be orders 1 and 0). A heap of order k >= 2 is its root, at its right end, over a
    // heap of order k-1 (on the left) and a heap of order k-2 (just before the root).
    let mut orders: Vec<usize> = Vec::new();
    let mut shown = Ranges::new();
    t.note("Grow: add each value as a new heap, or as the root over the last two heaps");
    for end in 0..n {
        let m = orders.len();
        if m >= 2 && orders[m - 2] == orders[m - 1] + 1 {
            let k = orders.pop().unwrap();
            *orders.last_mut().unwrap() = k + 2; // the two last heaps and the new value make one heap
        } else if m >= 1 && orders[m - 1] == 1 {
            orders.push(0);
        } else {
            orders.push(1);
        }
        shown.update(a, &orders, end);
        rectify(a, &orders, orders.len() - 1, end);
    }
    t.note("Shrink: the largest root is at the end; take it off and expose its two subheaps");
    for end in (0..n).rev() {
        let k = orders.pop().unwrap();
        a.mark(end, "done");
        if k >= 2 {
            orders.push(k - 1);
            orders.push(k - 2);
            shown.update(a, &orders, end - 1);
            let h = orders.len();
            rectify(a, &orders, h - 2, end - 1 - LEONARDO[k - 2]);
            rectify(a, &orders, h - 1, end - 1);
        } else {
            shown.update(a, &orders, end - 1);
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    smoothsort(&mut a, t);
}

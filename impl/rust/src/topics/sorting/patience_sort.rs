//! Patience sort: deal the values onto piles as in the card game, then merge the piles by their tops.

use algoviz::prelude::*;

/// Put each value on the leftmost pile whose top is at least as large. Returns the number of piles.
fn deal(a: &mut TracedArray, piles: &mut TracedBuckets, t: &Tracer) -> usize {
    let n = a.size();
    let mut count = 0;
    let mut top_from: Vec<i64> = vec![-1; n]; // for each pile, the position in a of the value now on top
    let mut before: Vec<i64> = vec![-1; n]; // for each position, the top of the pile to the left when its value was dealt
    t.note("Deal: each value goes on the leftmost pile whose top is at least as large, or starts a new pile");
    for i in 0..n {
        a.pointer("next", i);
        let value = a.get(i);
        // Every pile's top is smaller than the top of the pile to its right, so binary search finds the pile.
        let mut lo = 0;
        let mut hi = count;
        while lo < hi {
            let mid = (lo + hi) / 2;
            let top = piles.key(mid, piles.size(mid) - 1);
            if top < value {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        piles.put(lo, value);
        a.mark(i, "visited");
        before[i] = if lo > 0 { top_from[lo - 1] } else { -1 };
        top_from[lo] = i as i64;
        if lo == count {
            count += 1;
            t.set("pile count", count);
        }
    }
    a.pointer("next", -1);
    if count > 0 {
        // Following "the top to the left" back from the last pile spells out an increasing subsequence.
        t.note(format!(
            "Piles: {count}, the length of the longest increasing subsequence; one is marked"
        ));
        let mut i = top_from[count - 1];
        while i >= 0 {
            a.mark(i, "path");
            i = before[i as usize];
        }
    }
    count
}

/// Write the values back smallest first. Every pile is sorted with its smallest value on top.
fn merge(a: &mut TracedArray, piles: &mut TracedBuckets, count: usize, t: &Tracer) {
    if count == 0 {
        return;
    }
    t.note("Merge: the smallest value left is on top of some pile; a priority queue of the tops finds it");
    let mut tops = t.priority_queue::<usize>("pile tops"); // entries are piles, ordered by their tops
    for p in 0..count {
        let top = piles.key(p, piles.size(p) - 1);
        tops.push(p, top);
    }
    for k in 0..a.size() {
        let p = tops.pop();
        let size = piles.size(p);
        let value = piles.peek_key(p, size - 1);
        piles.remove(p, size - 1);
        a.set(k, value);
        a.mark(k, "done");
        if size > 1 {
            let top = piles.key(p, size - 2);
            tops.push(p, top);
        }
    }
}

fn patience_sort(a: &mut TracedArray, t: &Tracer) {
    let n = a.size();
    let mut piles = t.buckets("piles", n); // never more piles than values; the top of a pile is its last entry
    let count = deal(a, &mut piles, t);
    merge(a, &mut piles, count, t);
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    patience_sort(&mut a, t);
}

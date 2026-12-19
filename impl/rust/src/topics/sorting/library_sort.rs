//! Library sort (gapped insertion sort): keep gaps between the shelved values, so an insertion rarely has to shift far.

use algoviz::prelude::*;

/// Spread the `count` shelved values over the first 2 * count slots: value r goes to slot 2r + 1.
/// No value ever sits to the right of its new slot, so moving them from the right end leftwards never
/// overwrites a value that has not moved yet. Returns the new end of the used part.
fn rebalance(shelf: &mut TracedGrid, t: &Tracer, full: &mut [bool], count: usize) -> usize {
    t.note(format!("Shelved so far: {count}. Spread the shelf out, with a gap before each value"));
    let mut slots = Vec::new();
    for (s, &is_full) in full.iter().enumerate() {
        if is_full {
            slots.push(s);
        }
    }
    for r in (0..count).rev() {
        let old_slot = slots[r];
        let new_slot = 2 * r + 1;
        if old_slot != new_slot {
            let value = shelf.get(0, old_slot);
            shelf.clear(0, old_slot);
            full[old_slot] = false;
            shelf.set(0, new_slot, value);
            full[new_slot] = true;
        }
    }
    2 * count
}

/// Binary search the gapped shelf[0..end-1] for the slot that x goes in, after any equal values.
/// Every value left of `lo` is at most x and every value from `hi` on is larger. A probe that lands in a
/// gap walks right to the nearest value; if there is none before `hi`, the gaps can all be skipped.
fn search(shelf: &TracedGrid, t: &Tracer, full: &[bool], end: usize, x: i64) -> usize {
    let mut lo = 0;
    let mut hi = end;
    while lo < hi {
        t.set("search", format!("slots {} to {}", lo, hi - 1));
        let mid = lo + (hi - lo) / 2;
        let mut probe = mid;
        while probe < hi && !full[probe] {
            shelf.get(0, probe); // an empty slot: look one further right
            probe += 1;
        }
        if probe == hi {
            hi = mid; // only gaps from mid to hi
        } else if shelf.get(0, probe) <= x {
            lo = probe + 1;
        } else {
            hi = mid;
        }
    }
    t.set("search", Json::Null);
    lo
}

/// Put x into the gap at `slot`, or just before it; if both are taken, shift the run that starts at
/// `slot` one place right, into the first gap after it. Returns the number of values shifted.
fn place(shelf: &mut TracedGrid, full: &mut [bool], slot: usize, x: i64) -> usize {
    if !full[slot] {
        shelf.set(0, slot, x);
        full[slot] = true;
        return 0;
    }
    if slot > 0 && !full[slot - 1] {
        shelf.set(0, slot - 1, x);
        full[slot - 1] = true;
        return 0;
    }
    let mut gap = slot;
    while full[gap] {
        gap += 1;
    }
    for s in (slot + 1..=gap).rev() {
        let moved = shelf.get(0, s - 1);
        shelf.set(0, s, moved);
    }
    full[gap] = true;
    shelf.set(0, slot, x);
    gap - slot
}

/// Sort a, using a one-row shelf of 2n slots. After 1, 2, 4, 8, ... insertions the shelved values are
/// spread out again with a gap before each, so that later insertions find room nearby.
fn library_sort(a: &mut TracedArray, shelf: &mut TracedGrid, t: &Tracer) {
    let n = a.size();
    let mut full = vec![false; shelf.cols()]; // which slots of the shelf hold a value
    let mut end = 0; // slots from `end` on are all empty
    let mut shifts = 0; // values moved one slot right to make room
    for i in 0..n {
        if i > 0 && (i & (i - 1)) == 0 {
            end = rebalance(shelf, t, &mut full, i);
        }
        a.pointer("next", i);
        let x = a.get(i);
        t.set("inserting", x);
        let slot = search(shelf, t, &full, end, x);
        let moved = place(shelf, &mut full, slot, x);
        if moved > 0 {
            shifts += moved;
            t.set("shifts", shifts);
        }
        end = end.max(slot + 1);
        while end < shelf.cols() && full[end] {
            end += 1;
        }
        a.mark(i, "visited");
    }
    a.pointer("next", -1);
    t.set("inserting", Json::Null);
    // Take the values off the shelf in order, skipping the gaps.
    t.note("Take the values off the shelf from left to right, skipping the gaps");
    let mut k = 0;
    for s in 0..shelf.cols() {
        if full[s] {
            let value = shelf.get(0, s);
            a.set(k, value);
            a.mark(k, "done");
            k += 1;
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    let slots: Vec<String> = (0..2 * a.size()).map(|s| s.to_string()).collect();
    let mut shelf = t.table("shelf", &["shelf"], &slots);
    library_sort(&mut a, &mut shelf, t);
}

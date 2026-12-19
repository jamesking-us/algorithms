//! Meet in the middle: subset sum by listing the sums of each half and matching them up.

use algoviz::prelude::*;

/// Fill sums with the sum of every subset of values[lo .. hi - 1], in no particular order.
/// Entry `mask` is the subset that holds values[lo + k] exactly when bit k of mask is set.
fn subset_sums(values: &TracedArray, lo: usize, hi: usize, sums: &mut TracedArray) {
    sums.set(0, 0);
    let mut size = 1;
    for k in 0..hi - lo {
        values.pointer("item", lo + k);
        let value = values.get(lo + k);
        for mask in 0..size {
            // every subset so far, now with the item added
            let total = sums.get(mask);
            sums.set(size + mask, total + value);
        }
        size *= 2;
    }
    values.pointer("item", -1);
}

/// Fill sums with the sum of every subset of values[lo .. hi - 1], in increasing order.
/// masks[j] becomes the subset whose sum ends up at j: bit k is set when it holds values[lo + k].
fn sorted_subset_sums(values: &TracedArray, lo: usize, hi: usize, sums: &mut TracedArray, masks: &mut [usize]) {
    sums.set(0, 0);
    masks[0] = 0;
    let mut size: i64 = 1;
    for k in 0..hi - lo {
        values.pointer("item", lo + k);
        let value = values.get(lo + k);
        // The old sums, and the old sums plus the item, are two sorted lists. Merge them from
        // the back, so that no old sum is overwritten before it is read.
        let mut i = size - 1;
        let mut j = size - 1;
        for out in (0..2 * size).rev() {
            if j < 0 {
                break; // the old sums that are left are already in place
            }
            let with_item = sums.get(j) + value;
            if i >= 0 {
                let without = sums.get(i);
                if without > with_item {
                    sums.set(out, without);
                    masks[out as usize] = masks[i as usize];
                    i -= 1;
                    continue;
                }
            }
            sums.set(out, with_item);
            masks[out as usize] = masks[j as usize] | (1 << k);
            j -= 1;
        }
        size *= 2;
    }
    values.pointer("item", -1);
}

/// Binary search the sorted sums for need; return its index or -1.
fn find(sums: &TracedArray, need: i64) -> i64 {
    let mut lo: i64 = 0;
    let mut hi = sums.size() as i64 - 1;
    while lo <= hi {
        let mid = lo + (hi - lo) / 2;
        sums.pointer("mid", mid);
        let value = sums.get(mid);
        if value == need {
            return mid;
        }
        if value < need {
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    sums.pointer("mid", -1);
    -1
}

/// The indices that a subset mask of the half starting at lo picks.
fn chosen(lo: usize, mut mask: usize) -> Vec<usize> {
    let mut picked = Vec::new();
    let mut k = 0;
    while mask > 0 {
        if mask % 2 == 1 {
            picked.push(lo + k);
        }
        mask /= 2;
        k += 1;
    }
    picked
}

/// Is there a subset of values that adds up to target?
fn subset_sum(values: &TracedArray, t: &Tracer, target: i64) -> bool {
    t.set("target", target);
    let n = values.size();
    let half = n / 2;
    values.range("left half", 0, half as i64 - 1);
    values.range("right half", half, n as i64 - 1);
    t.set("brute force sums", 1i64 << n);
    t.set("sums listed", (1i64 << half) + (1i64 << (n - half)));

    let mut left = t.array("left sums", vec![0; 1 << half]);
    subset_sums(values, 0, half, &mut left);
    let mut right = t.array("right sums", vec![0; 1 << (n - half)]);
    let mut right_subsets = vec![0usize; right.size()];
    sorted_subset_sums(values, half, n, &mut right, &mut right_subsets);

    // For each left sum, the right half must supply exactly what is missing.
    for i in 0..left.size() {
        left.pointer("i", i);
        let need = target - left.get(i);
        t.set("need", need);
        let j = find(&right, need);
        if j >= 0 {
            left.mark(i, "path");
            right.mark(j, "path");
            let mut picked = chosen(0, i);
            for index in chosen(half, right_subsets[j as usize]) {
                picked.push(index);
            }
            let mut subset = String::new();
            for &index in &picked {
                values.mark(index, "path");
                let sep = if subset.is_empty() { "" } else { " + " };
                subset += &format!("{}{}", sep, values.peek(index));
            }
            t.set("subset", if subset.is_empty() { "empty".to_string() } else { subset });
            return true;
        }
        left.mark(i, "rejected");
    }
    left.pointer("i", -1);
    t.note("No left sum has its partner on the right: no subset adds up to the target");
    false
}

pub fn run(input: &Json, t: &Tracer) {
    let values = t.array("values", input["values"].as_i64_vec());
    subset_sum(&values, t, input["target"].as_i64());
}

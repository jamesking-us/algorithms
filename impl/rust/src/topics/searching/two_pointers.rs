//! Two pointers: find two values in a sorted array that add up to a target.

use algoviz::prelude::*;

/// Return indices (left, right), left < right, with a[left] + a[right] == target.
/// The array must be sorted. Returns None if no such pair exists.
fn pair_with_sum(a: &TracedArray, t: &Tracer, target: i64) -> Option<(i64, i64)> {
    t.set("target", target);
    let mut left: i64 = 0;
    let mut right = a.size() as i64 - 1;
    a.pointer("left", left);
    a.pointer("right", right);
    while left < right {
        let mut total = a.get(left);
        total += a.get(right);
        t.set("sum", total);
        if total == target {
            a.mark(left, "path");
            a.mark(right, "path");
            return Some((left, right));
        }
        if total < target {
            a.mark(left, "rejected"); // too small even with the largest value left
            left += 1;
            a.pointer("left", left);
        } else {
            a.mark(right, "rejected"); // too large even with the smallest value left
            right -= 1;
            a.pointer("right", right);
        }
    }
    t.note("The pointers met: no two values add up to the target");
    None
}

pub fn run(input: &Json, t: &Tracer) {
    let a = t.array("a", input["values"].as_i64_vec());
    pair_with_sum(&a, t, input["target"].as_i64());
}

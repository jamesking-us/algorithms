//! Jump search: jump ahead in blocks of about the square root of n, then scan one block.

use algoviz::prelude::*;

/// The largest r with r * r <= n, counted up exactly so every language agrees.
fn integer_sqrt(n: i64) -> i64 {
    let mut r = 0;
    while (r + 1) * (r + 1) <= n {
        r += 1;
    }
    r
}

/// How many elements binary search would read to find target, untraced, for comparison.
fn binary_search_probes(a: &TracedArray, target: i64) -> i64 {
    let mut lo: i64 = 0;
    let mut hi = a.size() as i64 - 1;
    let mut probes = 0;
    while lo <= hi {
        let mid = lo + (hi - lo) / 2;
        probes += 1;
        if a.peek(mid) == target {
            break;
        }
        if a.peek(mid) < target {
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    probes
}

/// Return an index of target in the sorted array a, or None if it is absent.
fn jump_search(a: &TracedArray, t: &Tracer, target: i64) -> Option<i64> {
    t.set("target", target);
    t.set("binary search probes", binary_search_probes(a, target));
    let n = a.size() as i64;
    if n == 0 {
        return None;
    }
    let step = integer_sqrt(n).max(1);
    t.set("step", step);
    let mut probes = 0;

    // Jump: look at the last element of each block until it is not less than the target.
    let mut start = 0;
    let mut end = step.min(n);
    a.range("block", start, end - 1);
    a.pointer("jump", end - 1);
    probes += 1;
    t.set("probes", probes);
    while a.get(end - 1) < target {
        a.mark(end - 1, "rejected"); // the whole block is smaller than the target
        start = end;
        if start >= n {
            a.pointer("jump", -1);
            a.range("block", 1, 0);
            t.note("Every block ends below the target: it is not in the array");
            return None;
        }
        end = (start + step).min(n);
        a.range("block", start, end - 1);
        a.pointer("jump", end - 1);
        probes += 1;
        t.set("probes", probes);
    }
    a.pointer("jump", -1);

    // Scan: the target, if present, is in this block.
    for i in start..end {
        a.pointer("scan", i);
        probes += 1;
        t.set("probes", probes);
        let value = a.get(i);
        if value == target {
            a.mark(i, "path");
            return Some(i);
        }
        if value > target {
            break;
        }
        a.mark(i, "rejected");
    }
    a.pointer("scan", -1);
    t.note("The scan passed the target's place: it is not in the array");
    None
}

pub fn run(input: &Json, t: &Tracer) {
    let a = t.array("a", input["values"].as_i64_vec());
    jump_search(&a, t, input["target"].as_i64());
}

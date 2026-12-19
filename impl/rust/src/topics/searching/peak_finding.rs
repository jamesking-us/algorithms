//! Peak finding: binary search on the slope finds a value no smaller than its neighbours, in a row of values
//! or, column by column, in a grid.

use algoviz::prelude::*;

/// Return an index i with a[i] >= a[i - 1] and a[i] >= a[i + 1] (a missing neighbour counts as smaller).
fn find_peak(a: &TracedArray, t: &Tracer) -> i64 {
    let mut lo: i64 = 0;
    let mut hi = a.size() as i64 - 1;
    a.range("search", lo, hi);
    while lo < hi {
        let mid = lo + (hi - lo) / 2;
        a.pointer("mid", mid);
        if a.less(mid, mid + 1) {
            // Uphill to the right: walking right from mid must reach a peak before the end.
            t.note(format!("a[{}] < a[{}]: the slope rises, so a peak lies to the right", mid, mid + 1));
            for i in lo..=mid {
                a.mark(i, "rejected");
            }
            lo = mid + 1;
        } else {
            // Level or downhill: walking left from mid + 1 must reach a peak at or after lo.
            t.note(format!("a[{}] >= a[{}]: the slope falls, so a peak lies at {} or to its left", mid, mid + 1, mid));
            for i in mid + 1..=hi {
                a.mark(i, "rejected");
            }
            hi = mid;
        }
        a.range("search", lo, hi);
    }
    a.pointer("mid", -1);
    a.mark(lo, "path");
    lo
}

/// Return (r, c) whose value is no smaller than the four cells around it.
fn find_peak_2d(m: &TracedGrid, t: &Tracer) -> (i64, i64) {
    let mut lo: i64 = 0;
    let mut hi = m.cols() as i64 - 1;
    loop {
        let mid = lo + (hi - lo) / 2;
        t.set("column", mid);
        // The largest value in the middle column is no smaller than anything above or below it.
        let mut best: i64 = 0;
        let mut top = m.get(0, mid);
        for r in 1..m.rows() as i64 {
            let value = m.get(r, mid);
            if value > top {
                best = r;
                top = value;
            }
        }
        m.mark(best, mid, "active");
        let left = if mid > 0 { m.get(best, mid - 1) } else { top };
        if left > top {
            t.note(format!(
                "{left} on the left beats the column's largest, {top}: a peak lies in the columns to the left"
            ));
            for c in mid..=hi {
                for r in 0..m.rows() {
                    m.mark(r, c, "rejected");
                }
            }
            hi = mid - 1;
            continue;
        }
        let right = if mid < m.cols() as i64 - 1 { m.get(best, mid + 1) } else { top };
        if right > top {
            t.note(format!(
                "{right} on the right beats the column's largest, {top}: a peak lies in the columns to the right"
            ));
            for c in lo..=mid {
                for r in 0..m.rows() {
                    m.mark(r, c, "rejected");
                }
            }
            lo = mid + 1;
            continue;
        }
        t.note(format!("{top} is the largest in its column and no smaller than its left and right neighbours: a peak"));
        m.mark(best, mid, "path");
        return (best, mid);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    if input.contains("values") {
        let a = t.array("a", input["values"].as_i64_vec());
        find_peak(&a, t);
    } else {
        let m = t.grid("heights", &input["heights"]);
        find_peak_2d(&m, t);
    }
}

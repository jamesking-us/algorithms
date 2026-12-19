//! Kahan summation: carry the low-order part that each floating-point addition rounds away in a second variable,
//! the compensation, and feed it back into the next addition. Compared with adding naively, adding the smallest
//! first and adding in pairs, against the exact sum.
//!
//! The terms are whole numbers, so every sum the doubles produce is a whole number too, and the exact sum is
//! computed with 64-bit integers. Doubles hold every whole number up to 2^53 exactly; above it they are 2 apart.

use algoviz::prelude::*;

/// The sum of values[lo:hi], as the sum of its two halves.
fn pairwise(values: &[f64], lo: usize, hi: usize) -> f64 {
    if hi - lo == 1 {
        return values[lo];
    }
    let mid = (lo + hi) / 2;
    let left = pairwise(values, lo, mid);
    let right = pairwise(values, mid, hi);
    left + right
}

/// The terms in order of size, smallest first, ties in their original order (insertion sort).
fn smallest_first(terms: &[i64]) -> Vec<i64> {
    let mut order = terms.to_vec();
    for i in 1..order.len() {
        let mut k = i;
        while k > 0 && order[k - 1].abs() > order[k].abs() {
            order.swap(k - 1, k);
            k -= 1;
        }
    }
    order
}

/// Add the terms four ways and return the error of each (naive, smallest first, pairwise and Kahan), and last
/// the error of the double nearest to the exact sum.
fn summation(terms: &[i64], t: &Tracer) -> Vec<i64> {
    let n = terms.len();
    let series = ["naive", "smallest first", "Kahan", "compensation"];
    let chart = t.plot_with(
        "running error",
        &series,
        "terms added",
        "computed - exact",
        &PlotOptions { steps: &series, ..Default::default() },
    );
    let mut table = t.table("results", &["naive", "smallest first", "pairwise", "Kahan", "nearest double"], &["error"]);
    let ordered = smallest_first(terms);
    let mut exact: i64 = 0; // the true running sum, in 64-bit integers
    let mut exact_sorted: i64 = 0;
    let mut naive = 0.0;
    let mut sorted_sum = 0.0;
    let mut total = 0.0; // Kahan's running sum
    let mut c = 0.0; // Kahan's compensation: minus the part of the sum that has been rounded away
    for i in 0..n {
        let x = terms[i] as f64;
        exact += terms[i];
        exact_sorted += ordered[i];
        naive += x;
        sorted_sum += ordered[i] as f64;
        let y = x - c; // the term, corrected by what the last addition lost
        let s = total + y; // big + small: the low bits of y are lost here
        c = (s - total) - y; // (what was really added) - (what we meant to add)
        total = s;
        chart.add("naive", i + 1, (naive as i64 - exact) as f64);
        chart.add("smallest first", i + 1, (sorted_sum as i64 - exact_sorted) as f64);
        chart.add("Kahan", i + 1, (total as i64 - exact) as f64);
        chart.add("compensation", i + 1, -(c as i64) as f64);
    }
    let values: Vec<f64> = terms.iter().map(|&v| v as f64).collect();
    let in_pairs = pairwise(&values, 0, n);
    let results = [naive as i64, sorted_sum as i64, in_pairs as i64, total as i64];
    let mut errors = Vec::new();
    for row in 0..4 {
        let error = results[row] - exact;
        errors.push(error);
        table.set(row, 0, error);
        table.mark(row, 0, if error == 0 { "done" } else { "rejected" });
    }
    // The exact sum rounded once: the best any sum of doubles can return.
    let nearest = exact as f64 as i64;
    table.set(4, 0, nearest - exact);
    t.set("exact sum", exact.to_string());
    errors.push(nearest - exact);
    errors
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Exact");
    t.legend("rejected", "Off");
    let terms = input["terms"].as_i64_vec();
    t.note(format!(
        "Add {} whole numbers in doubles. Up to 2^53 = 9007199254740992 doubles are 1 apart, above it 2 apart, and so on: a sum that falls between two doubles is rounded to the nearer one",
        terms.len()
    ));
    let errors = summation(&terms, t);
    t.set("naive error", errors[0]);
    t.set("Kahan error", errors[3]);
    t.note(format!(
        "Off by: naive {}, smallest first {}, pairwise {}, Kahan {}",
        errors[0], errors[1], errors[2], errors[3]
    ));
    if errors[4] == 0 {
        t.note("The exact sum is itself a double, so a perfect method would be off by 0");
    } else {
        t.note(format!(
            "The exact sum falls between two doubles: the nearer is off by {}, and no method can do better",
            errors[4]
        ));
    }
    if errors[3] != errors[4] {
        let mut size: i64 = 0;
        for &v in &terms {
            size += v.abs();
        }
        t.note(format!(
            "Kahan's promise is an error of about two roundings of the sum of the sizes of the terms, {size} here, not of the sum itself: when terms cancel, the compensation is rounded away too"
        ));
    }
}

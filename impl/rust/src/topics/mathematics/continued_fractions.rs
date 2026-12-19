//! Continued fractions: write x as a0 + 1/(a1 + 1/(a2 + ...)), and cut the expansion short for the best
//! rational approximations of x.
//!
//! Each term is the whole part of what is left, and the next step expands one over the fractional part.
//! For a fraction this is Euclid's algorithm. For (P + √D)/Q it stays exact in whole numbers, because
//! one over such a number is again of that form. The convergents p/q, the expansion cut after each term,
//! come from p_k = a_k·p_(k−1) + p_(k−2), and likewise for q, and they close in on x from alternate sides.

use algoviz::prelude::*;

// the columns of the table
const TOP: usize = 0;
const BOTTOM: usize = 1;
const A: usize = 2;
const P: usize = 3;
const Q: usize = 4;
const VALUE: usize = 5;
const ERROR: usize = 6;

/// The square root by Newton's iteration.
///
/// Written out, with a fixed number of steps, so that all four languages of this site compute
/// exactly the same digits. In your own code, call the library's sqrt.
fn square_root(value: f64) -> f64 {
    if value <= 0.0 {
        return 0.0;
    }
    let mut root = (value + 1.0) / 2.0; // never below the true root
    for _ in 0..60 {
        root = (root + value / root) / 2.0;
    }
    root
}

/// The largest whole number whose square is at most n.
fn whole_root(n: i64) -> i64 {
    let mut s = 0;
    while (s + 1) * (s + 1) <= n {
        s += 1;
    }
    s
}

type Convergents = Vec<[i64; 2]>;

/// Record term a in row k, and the convergent it completes: p_k = a·p_(k−1) + p_(k−2), likewise q.
fn add_convergent(table: &mut TracedGrid, chart: &TracedPlot, k: usize, a: i64, convergents: &mut Convergents, x: f64) {
    let [p_before, q_before] = convergents[convergents.len() - 1];
    let [p_two, q_two] = convergents[convergents.len() - 2];
    let p = a * p_before + p_two;
    let q = a * q_before + q_two;
    convergents.push([p, q]);
    table.set(k, A, a);
    table.set(k, P, p);
    table.set(k, Q, q);
    let value = p as f64 / q as f64;
    table.set_real(k, VALUE, value);
    chart.add("p/q", k, value);
    table.set_real(k, ERROR, value - x); // the sign alternates: below x, above, below, ...
    if value == x {
        table.mark(k, VALUE, "path");
    }
}

/// Return the terms of numerator/denominator (both positive): Euclid's algorithm, keeping the quotients.
fn expand_fraction(
    numerator: i64,
    denominator: i64,
    table: &mut TracedGrid,
    chart: &TracedPlot,
    t: &Tracer,
) -> Vec<i64> {
    let x = numerator as f64 / denominator as f64;
    let mut convergents: Convergents = vec![[0, 1], [1, 0]]; // p_(−2)/q_(−2) and p_(−1)/q_(−1), which start the recurrence
    let mut terms = Vec::new();
    let mut top = numerator;
    let mut bottom = denominator;
    let mut k = 0;
    while bottom != 0 {
        table.set(k, TOP, top);
        table.set(k, BOTTOM, bottom);
        let a = top / bottom; // the whole part of top/bottom
        terms.push(a);
        add_convergent(table, chart, k, a, &mut convergents, x);
        let rest = top - a * bottom; // one over the fractional part: bottom/(top mod bottom)
        top = bottom;
        bottom = rest;
        k += 1;
    }
    t.note(format!(
        "The remainder is 0 after {k} terms: a fraction has a finite expansion, and its last convergent is the fraction in lowest terms"
    ));
    terms
}

/// Return the first count terms of (p0 + √d)/q0.
///
/// d is not a perfect square, q0 > 0 divides d − p0², and the number is √d itself (p0 = 0, q0 = 1) or
/// reduced (above 1, with its conjugate (p0 − √d)/q0 between −1 and 0). Then every P and Q stays positive.
fn expand_quadratic(
    (p0, d, q0): (i64, i64, i64),
    count: usize,
    table: &mut TracedGrid,
    chart: &TracedPlot,
    t: &Tracer,
) -> Vec<i64> {
    let x = (p0 as f64 + square_root(d as f64)) / q0 as f64;
    let s = whole_root(d);
    let mut convergents: Convergents = vec![[0, 1], [1, 0]];
    let mut terms = Vec::new();
    let mut p = p0;
    let mut q = q0;
    for k in 0..count {
        table.set(k, TOP, p);
        table.set(k, BOTTOM, q);
        let a = (p + s) / q; // the whole part of (p + √d)/q, since √d lies between s and s + 1
        terms.push(a);
        add_convergent(table, chart, k, a, &mut convergents, x);
        // (p + √d)/q − a = (√d − (a·q − p))/q, and one over it is (a·q − p + √d) / ((d − (a·q − p)²)/q).
        p = a * q - p;
        q = (d - p * p) / q;
    }
    t.note("The terms of a quadratic irrational repeat for ever: Lagrange's theorem");
    terms
}

/// How many terms a fraction has, so that the table has a row for each.
fn count_terms(mut numerator: i64, mut denominator: i64) -> usize {
    let mut count = 0;
    while denominator != 0 {
        let rest = numerator % denominator;
        numerator = denominator;
        denominator = rest;
        count += 1;
    }
    count
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("path", "Exactly x");
    let chart = t.plot("convergents", &["p/q", "x"], "k", "value");
    let fraction = input.contains("numerator");
    let x;
    let rows;
    let top;
    let bottom;
    if fraction {
        x = input["numerator"].as_i64() as f64 / input["denominator"].as_i64() as f64;
        rows = count_terms(input["numerator"].as_i64(), input["denominator"].as_i64());
        top = "dividend";
        bottom = "divisor";
    } else {
        x = (input["P"].as_i64() as f64 + square_root(input["D"].as_i64() as f64)) / input["Q"].as_i64() as f64;
        rows = input["terms"].as_usize();
        top = "P";
        bottom = "Q";
    }
    t.set("x", x);
    chart.add("x", 0, x);
    chart.add("x", rows as i64 - 1, x);
    let mut labels = Vec::new();
    for k in 0..rows {
        labels.push(k.to_string());
    }
    let mut table = t.table("expansion", &labels, &[top, bottom, "a", "p", "q", "p/q", "p/q - x"]);
    if fraction {
        expand_fraction(input["numerator"].as_i64(), input["denominator"].as_i64(), &mut table, &chart, t);
    } else {
        expand_quadratic((input["P"].as_i64(), input["D"].as_i64(), input["Q"].as_i64()), rows, &mut table, &chart, t);
    }
}

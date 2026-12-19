//! Pollard's rho: find a factor of n by following x → x² + c (mod n) at two speeds until the gap between them shares a factor with n.

use algoviz::prelude::*;

const X: usize = 0; // the columns of each attempt's table
const Y: usize = 1;
const GAP: usize = 2;
const GCD: usize = 3;
const X_MOD: usize = 4;
const Y_MOD: usize = 5;
const MOST_ATTEMPTS: i64 = 20;

fn gcd(mut a: i64, mut b: i64) -> i64 {
    while b != 0 {
        let r = a % b;
        a = b;
        b = r;
    }
    a
}

/// The next number in the sequence. n is below 2^31, so x·x is below 2^62.
fn step(x: i64, c: i64, n: i64) -> i64 {
    (x * x + c) % n
}

/// How many steps the attempt with this c takes, so that its table has a row for each.
fn count_steps(n: i64, c: i64, start: i64) -> usize {
    let (mut x, mut y) = (start, start);
    let mut d = 1;
    let mut steps = 0;
    while d == 1 {
        x = step(x, c, n);
        y = step(step(y, c, n), c, n);
        d = gcd((x - y).abs(), n);
        steps += 1;
    }
    steps
}

/// Run one attempt: return a factor of n found by Floyd's cycle detection, or n itself if the attempt fails.
fn attempt(n: i64, c: i64, start: i64, t: &Tracer) -> i64 {
    let rows = count_steps(n, c, start) + 1;
    let row_labels: Vec<String> = (0..rows).map(|i| i.to_string()).collect();
    let mut table = t.table(&format!("c = {c}"), &row_labels, &["x", "y", "|x − y|", "gcd", "x mod p", "y mod p"]);
    let (mut x, mut y) = (start, start); // the tortoise x moves one step at a time, the hare y two
    table.set(0, X, x);
    table.set(0, Y, y);
    let mut d = 1;
    let mut i = 0;
    while d == 1 {
        x = step(x, c, n);
        y = step(step(y, c, n), c, n);
        i += 1;
        table.set(i, X, x);
        table.set(i, Y, y);
        let gap = (x - y).abs();
        table.set(i, GAP, gap);
        // Modulo an unknown prime factor p the sequence repeats long before it does modulo n. Once x and y
        // have met modulo p, p divides their gap, and the greatest common divisor gives it away.
        d = gcd(gap, n);
        table.set(i, GCD, d);
    }
    if d == n {
        table.mark(i, GCD, "rejected");
        t.note(format!(
            "x and y met modulo n itself, so the gcd is {n}: no factor this time. Try again with c = {}",
            c + 1
        ));
        return d;
    }
    table.mark(i, GCD, "path");
    t.note(format!(
        "{d} divides {n}. Modulo {d}, the two sequences had already met while x and y were still different"
    ));
    for row in 0..rows {
        let x_mod = table.value(row, X) % d;
        table.set(row, X_MOD, x_mod);
        let y_mod = table.value(row, Y) % d;
        table.set(row, Y_MOD, y_mod);
    }
    table.mark(i, X_MOD, "path");
    table.mark(i, Y_MOD, "path");
    d
}

/// Return a factor of n other than 1 and n, or n if every attempt fails. n must be odd, composite and below 2^31.
fn pollard_rho(n: i64, start: i64, t: &Tracer) -> i64 {
    for c in 1..=MOST_ATTEMPTS {
        t.set("c", c);
        let d = attempt(n, c, start, t);
        if d != n {
            t.note(format!("{n} = {d} × {}", n / d));
            return d;
        }
    }
    n
}

pub fn run(input: &Json, t: &Tracer) {
    pollard_rho(input["n"].as_i64(), input["start"].as_i64(), t);
}

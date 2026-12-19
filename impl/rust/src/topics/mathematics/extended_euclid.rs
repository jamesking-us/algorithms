//! Extended Euclid: the greatest common divisor of a and b, and whole numbers x and y with a·x + b·y equal to it.

use algoviz::prelude::*;

const Q: usize = 0; // the columns of the table
const R: usize = 1;
const X: usize = 2;
const Y: usize = 3;

/// The greatest common divisor g of a and b, with coefficients that make it: a·x + b·y = g.
struct Bezout {
    g: i64,
    #[allow(dead_code)]
    x: i64,
    y: i64,
}

/// How many divisions Euclid's algorithm makes for a and b, so that the table has a row for each.
fn count_divisions(mut a: i64, mut b: i64) -> usize {
    let mut count = 0;
    while b != 0 {
        (a, b) = (b, a % b);
        count += 1;
    }
    count
}

/// Return g, x and y where g is the greatest common divisor of a and b, and a·x + b·y = g.
/// Neither number may be negative, and both must be below 2^30.
fn extended_gcd(a: i64, b: i64, t: &Tracer) -> Bezout {
    let rows = count_divisions(a, b) + 2;
    let row_labels: Vec<String> = (0..rows).map(|i| i.to_string()).collect();
    let mut table = t.table("table", &row_labels, &["q", "r", "x", "y"]);
    // Every row keeps r = a·x + b·y true. The first two rows say so for a and b themselves.
    let (mut old_r, mut old_x, mut old_y) = (a, 1, 0);
    table.set(0, R, old_r);
    table.set(0, X, old_x);
    table.set(0, Y, old_y);
    let (mut r, mut x, mut y) = (b, 0, 1);
    table.set(1, R, r);
    table.set(1, X, x);
    table.set(1, Y, y);

    let mut i = 1; // the row that holds r, x and y
    while r != 0 {
        let q = old_r / r;
        // The next row is the row before, minus q times this row. The equation stays true.
        (old_r, r) = (r, old_r - q * r);
        (old_x, x) = (x, old_x - q * x);
        (old_y, y) = (y, old_y - q * y);
        i += 1;
        table.set(i, Q, q);
        table.set(i, R, r);
        table.set(i, X, x);
        table.set(i, Y, y);
    }

    // The last row whose remainder is not zero holds the answer.
    table.mark(i - 1, R, "path");
    table.mark(i - 1, X, "path");
    table.mark(i - 1, Y, "path");
    t.note(format!("{a} × {old_x} + {b} × {old_y} = {old_r}"));
    Bezout { g: old_r, x: old_x, y: old_y }
}

/// Return the number below modulus that gives 1 when multiplied by a, modulo modulus, or nothing if there is none.
fn modular_inverse(a: i64, modulus: i64, t: &Tracer) -> Option<i64> {
    let found = extended_gcd(modulus, a, t);
    if found.g != 1 {
        t.note(format!("{a} and {modulus} share the factor {}, so {a} has no inverse modulo {modulus}", found.g));
        return None;
    }
    // modulus·x + a·y = 1, and modulo the modulus the first term vanishes: a·y = 1.
    let inverse = (found.y % modulus + modulus) % modulus; // y may be negative: bring it into 0 to modulus - 1
    t.set("inverse", inverse);
    t.note(format!(
        "{a} × {inverse} leaves 1 when divided by {modulus}: {inverse} is the inverse of {a} modulo {modulus}"
    ));
    Some(inverse)
}

pub fn run(input: &Json, t: &Tracer) {
    let a = input["a"].as_i64();
    if input.contains("modulus") {
        modular_inverse(a, input["modulus"].as_i64(), t);
    } else {
        extended_gcd(a, input["b"].as_i64(), t);
    }
}

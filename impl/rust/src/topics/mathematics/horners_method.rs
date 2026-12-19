//! Horner's method: evaluate a polynomial with one multiplication and one addition per coefficient.
//!
//! Written out, 2x³ − 6x² + 2x − 1 is ((2x − 6)x + 2)x − 1: start with the leading coefficient, then
//! repeatedly multiply by x and add the next one. The running values are also the coefficients of the
//! quotient when the polynomial is divided by (x − c), which is why the same table is called synthetic division.

use algoviz::prelude::*;

/// Return p(c). coefficients holds the polynomial's coefficients, the highest power first.
///
/// Row 0 of the division table receives each running value times c, carried to the next column;
/// row 1 receives the running values. All but the last of these are the quotient of p(x) / (x − c),
/// and the last is the remainder, p(c).
fn horner(coefficients: &TracedArray, c: i64, division: &mut TracedGrid, t: &Tracer) -> i64 {
    let mut running = 0;
    let mut multiplications = 0;
    for i in 0..coefficients.size() {
        coefficients.pointer("next", i);
        let carried = running * c;
        if i > 0 {
            multiplications += 1;
            division.set(0, i, carried);
        }
        running = carried + coefficients.get(i);
        division.set(1, i, running);
        coefficients.mark(i, "done");
        t.set("value", running);
        t.set("multiplications", multiplications);
    }
    coefficients.pointer("next", -1);
    running
}

/// x − c as text: "x − 3", or "x + 2" when c is −2.
fn divisor(c: i64) -> String {
    if c >= 0 { format!("x − {c}") } else { format!("x + {}", -c) }
}

pub fn run(input: &Json, t: &Tracer) {
    let values = input["coefficients"].as_i64_vec();
    let c = input["x"].as_i64();
    let n = values.len();
    let mut powers = Vec::new();
    for i in 0..n {
        let power = n - 1 - i;
        powers.push(if power == 0 {
            "1".to_string()
        } else if power == 1 {
            "x".to_string()
        } else {
            format!("x^{power}")
        });
    }
    let coefficients = t.array("coefficients", values);
    let mut division = t.table("division", &[format!("carried × {c}"), "running value".to_string()], &powers);
    t.set("x", c);
    let result = horner(&coefficients, c, &mut division, t);
    for i in 0..n - 1 {
        division.mark(1, i, "path");
    }
    division.mark(1, n - 1, "target");
    if result == 0 {
        t.note(format!(
            "p({c}) = 0, so {} divides p exactly: the other running values are the quotient's coefficients",
            divisor(c)
        ));
    } else {
        t.note(format!(
            "p({c}) = {result}. It is also the remainder when p is divided by {}; the other running values are the quotient",
            divisor(c)
        ));
    }
}

//! Chinese remainder theorem: find x from its remainders, combining the congruences x ≡ a (mod m) two at a time.

use algoviz::prelude::*;

const A: usize = 0; // the columns of the congruence table
const M: usize = 1;
const CHECK: usize = 2;
const X: usize = 0; // the columns of the table of combined congruences
const MODULUS: usize = 1;
const GCD: usize = 2;
const INVERSE: usize = 3;
const K: usize = 4;

/// g, the greatest common divisor of a and b, with a·x + b·y = g.
#[allow(dead_code)]
struct Bezout {
    g: i64,
    x: i64,
    y: i64,
}

/// Extended Euclid (its own topic).
fn extended_gcd(a: i64, b: i64) -> Bezout {
    let (mut old_r, mut r) = (a, b);
    let (mut old_x, mut x) = (1, 0);
    let (mut old_y, mut y) = (0, 1);
    while r != 0 {
        let q = old_r / r;
        let next_r = old_r - q * r;
        old_r = r;
        r = next_r;
        let next_x = old_x - q * x;
        old_x = x;
        x = next_x;
        let next_y = old_y - q * y;
        old_y = y;
        y = next_y;
    }
    Bezout { g: old_r, x: old_x, y: old_y }
}

/// The remainder of a divided by m, from 0 to m - 1 even when a is negative.
fn floor_mod(a: i64, m: i64) -> i64 {
    (a % m + m) % m
}

/// Return x and M: every number ≡ x (mod M) satisfies all the congruences x ≡ a (mod m), or nothing if none does.
/// Each pair is (a, m) with 0 <= a < m. The least common multiple of the moduli must be below 2^31.
fn chinese_remainder(congruences: &[(i64, i64)], t: &Tracer) -> Option<(i64, i64)> {
    let count = congruences.len();
    let row_labels: Vec<String> = (0..count).map(|i| (i + 1).to_string()).collect();
    let mut table = t.table("congruences", &row_labels, &["a", "m", "x mod m"]);
    for i in 0..count {
        table.set(i, A, congruences[i].0);
        table.set(i, M, congruences[i].1);
    }
    let mut step_labels = vec!["1".to_string()];
    for i in 1..count {
        step_labels.push(format!("1 to {}", i + 1));
    }
    let mut steps = t.table("combined", &step_labels, &["x", "M", "g", "inverse", "k"]);
    let mut x = table.get(0, A); // the first congruence on its own: x ≡ a (mod m)
    let mut modulus = table.get(0, M);
    steps.set(0, X, x);
    steps.set(0, MODULUS, modulus);
    for i in 1..count {
        let a = table.get(i, A);
        let m = table.get(i, M);
        // Every solution so far is x + modulus·k. Find the k with x + modulus·k ≡ a (mod m), i.e. modulus·k ≡ a − x.
        let found = extended_gcd(modulus, m); // modulus·u + m·v = g
        let g = found.g;
        steps.set(i, GCD, g);
        let difference = a - x;
        if difference % g != 0 {
            // modulus·k − (a − x) is a multiple of m, so g, which divides both modulus and m, must divide a − x.
            steps.mark(i, GCD, "rejected");
            t.note(format!("{g} divides both moduli but not {a} − {x} = {difference}: no number satisfies them all"));
            return None;
        }
        let step = m / g; // k only matters modulo m / g
        let inverse = floor_mod(found.x, step); // (modulus / g)·u ≡ 1 (mod m / g)
        steps.set(i, INVERSE, inverse);
        let k = floor_mod(difference / g, step) * inverse % step;
        steps.set(i, K, k);
        x += modulus * k;
        modulus = modulus / g * m; // the least common multiple of the moduli so far
        steps.set(i, X, x);
        steps.set(i, MODULUS, modulus);
        t.note(format!(
            "x = {x} works for congruences 1 to {}, and so does every number that differs from it by a multiple of {modulus}",
            i + 1
        ));
    }
    steps.mark(count - 1, X, "path");
    steps.mark(count - 1, MODULUS, "path");
    for i in 0..count {
        // check: divide x by each modulus
        let m = table.get(i, M);
        table.set(i, CHECK, x % m);
        table.mark(i, CHECK, "done");
    }
    Some((x, modulus))
}

pub fn run(input: &Json, t: &Tracer) {
    let congruences: Vec<(i64, i64)> =
        input["congruences"].as_array().iter().map(|pair| (pair[0].as_i64(), pair[1].as_i64())).collect();
    chinese_remainder(&congruences, t);
}

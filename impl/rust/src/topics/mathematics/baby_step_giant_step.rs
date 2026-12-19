//! Baby-step giant-step: solve a^x ≡ b (mod p) in about √p steps instead of p.
//!
//! Write the unknown exponent as x = i·m + j with m about √p and 0 ≤ i, j < m. Then a^x = b becomes
//! a^j = b · a^(−m·i). Store the m baby steps a^0, a^1, ..., a^(m−1) in a hash table, then take giant
//! steps b, b·a^(−m), b·a^(−2m), ... and look each one up. The first match gives x.

use algoviz::prelude::*;

const BABY: usize = 0; // the rows of the steps table
const GIANT: usize = 1;

/// base to the power exponent, modulo modulus, by repeated squaring. The modulus is below 2^31.
fn power_mod(mut base: i64, mut exponent: i64, modulus: i64) -> i64 {
    let mut result = 1 % modulus;
    base %= modulus;
    while exponent > 0 {
        if exponent % 2 == 1 {
            result = result * base % modulus;
        }
        base = base * base % modulus;
        exponent /= 2;
    }
    result
}

/// The exponent stored with key in the table, or nothing if key is not there.
fn find(table: &TracedBuckets, key: i64) -> Option<i64> {
    let bucket = key % table.count() as i64;
    table.probe(bucket);
    for i in 0..table.size(bucket) {
        if table.key(bucket, i) == key {
            return Some(table.value(bucket, i));
        }
    }
    None
}

/// Return the smallest x ≥ 0 with a^x ≡ b (mod p), or nothing if there is none.
///
/// p is a prime below 2^31, a and b are from 1 to p − 1, and the steps table has a column for each of
/// the m = ⌈√p⌉ steps.
fn discrete_log(a: i64, b: i64, p: i64, table: &mut TracedBuckets, steps: &mut TracedGrid, t: &Tracer) -> Option<i64> {
    let m = steps.cols() as i64;
    t.set("m", m);
    // Baby steps: a^j for j = 0 .. m − 1, each stored with its exponent j.
    let mut value = 1;
    for j in 0..m {
        steps.set(BABY, j, value);
        if find(table, value).is_some() {
            steps.mark(BABY, j, "rejected"); // a repeat: the smaller exponent is already stored
        } else {
            table.put_value(value % table.count() as i64, value, j);
        }
        value = value * a % p;
    }
    // Giant steps: b · a^(−m·i) for i = 0 .. m − 1. Multiplying by a^(−m) jumps the exponent back by m.
    let factor = power_mod(power_mod(a, p - 2, p), m, p); // a^(−m): by Fermat, a^(p−2) is the inverse of a
    t.set("a^(-m)", factor);
    let mut gamma = b % p;
    for i in 0..m {
        steps.set(GIANT, i, gamma);
        if let Some(j) = find(table, gamma) {
            steps.mark(BABY, j, "path");
            steps.mark(GIANT, i, "path");
            let x = i * m + j;
            t.set("x", x);
            t.note(format!("{a}^{j} ≡ {b} · {a}^(-{m}·{i}) (mod {p}), so {a}^({i}·{m} + {j}) ≡ {b}: x = {x}"));
            return Some(x);
        }
        steps.mark(GIANT, i, "visited");
        gamma = gamma * factor % p;
    }
    t.note(format!("No giant step meets a baby step: no power of {a} is {b} modulo {p}"));
    None
}

/// m = ⌈√p⌉, the smallest m with m·m ≥ p, so that i·m + j covers every exponent below p.
fn steps_for(p: i64) -> i64 {
    let mut m = 1;
    while m * m < p {
        m += 1;
    }
    m
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("rejected", "Repeat");
    let a = input["a"].as_i64();
    let b = input["b"].as_i64();
    let p = input["p"].as_i64();
    t.set("a", a);
    t.set("b", b);
    t.set("p", p);
    let m = steps_for(p);
    let mut table = t.buckets("baby steps", input["buckets"].as_i64());
    let mut columns = Vec::new();
    for k in 0..m {
        columns.push(k.to_string());
    }
    let mut steps = t.table("steps", &["a^j", "b·a^(-m·i)"], &columns);
    discrete_log(a, b, p, &mut table, &mut steps, t);
}

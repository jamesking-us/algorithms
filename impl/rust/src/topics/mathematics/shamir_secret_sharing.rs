//! Shamir secret sharing over a small prime field. The secret is the constant term of a random polynomial of
//! degree k - 1; share x is the polynomial's value at x. Any k shares rebuild the secret by Lagrange interpolation
//! at x = 0, while k - 1 shares fit every possible secret equally well.

use algoviz::prelude::*;

// columns of the interpolation table
const X: usize = 0;
const Y: usize = 1;
const NUMERATOR: usize = 2;
const DENOMINATOR: usize = 3;
const INVERSE: usize = 4;
const TERM: usize = 5;

/// The number b with a * b = 1 (mod p), by the extended Euclidean algorithm. `a` is not a multiple of p.
fn inverse(a: i64, p: i64) -> i64 {
    let (mut r_old, mut r) = (a, p);
    let (mut s_old, mut s) = (1, 0); // r_old = s_old * a (mod p) and r = s * a (mod p) throughout
    while r != 0 {
        let q = r_old / r;
        let r_next = r_old - q * r;
        r_old = r;
        r = r_next;
        let s_next = s_old - q * s;
        s_old = s;
        s = s_next;
    }
    (s_old.rem_euclid(p) + p).rem_euclid(p)
}

/// A short public fingerprint of the secret: the low 16 bits of the 32-bit FNV-1a hash of its decimal digits.
fn check_value(secret: i64) -> i64 {
    let mut h: u32 = 2166136261;
    for ch in secret.to_string().bytes() {
        h ^= ch as u32;
        h = h.wrapping_mul(16777619);
    }
    (h & 0xFFFF) as i64
}

fn hex4(value: i64) -> String {
    format!("{value:04x}")
}

/// The polynomial's value at x, by Horner's rule, modulo p.
fn evaluate(coefficients: &[i64], x: i64, p: i64) -> i64 {
    let mut value = 0;
    for &c in coefficients.iter().rev() {
        value = (value * x + c).rem_euclid(p);
    }
    value
}

/// The value at `at` of the one polynomial of degree below xs.len() through the points, by Lagrange's formula:
/// the sum over the points j of y_j times the product of (at - x_m) / (x_j - x_m) over the other points m.
/// With a table, each point's working is shown in its row.
fn interpolate(xs: &[i64], ys: &[i64], at: i64, p: i64, mut work: Option<&mut TracedGrid>) -> i64 {
    let mut total = 0;
    for j in 0..xs.len() {
        let mut numerator = 1;
        let mut denominator = 1;
        for m in 0..xs.len() {
            if m != j {
                numerator = (numerator * (at - xs[m] + p).rem_euclid(p)).rem_euclid(p);
                denominator = (denominator * (xs[j] - xs[m] + p).rem_euclid(p)).rem_euclid(p);
            }
        }
        let inv = inverse(denominator, p);
        let term = (ys[j] * numerator).rem_euclid(p) * inv % p;
        if let Some(work) = work.as_deref_mut() {
            work.set(j, NUMERATOR, numerator);
            work.set(j, DENOMINATOR, denominator);
            work.set(j, INVERSE, inv);
            work.set(j, TERM, term);
        }
        total = (total + term) % p;
    }
    total
}

/// Choose the polynomial and hand out shares 1 to n. Returns the shares table.
fn deal(secret: i64, (k, n, p): (i64, i64, i64), prng: &mut Prng, t: &Tracer) -> TracedGrid {
    let mut coefficients = vec![secret];
    for _ in 1..k {
        coefficients.push(prng.next_int(p));
    }
    let mut names = Vec::new();
    for j in 0..k {
        names.push(format!("a{j}"));
    }
    t.labelled_array("coefficients", coefficients.clone(), &names);
    let mut columns = Vec::new();
    for x in 1..=n {
        columns.push(format!("x={x}"));
    }
    let mut shares = t.table("shares", &["dealt", "received"], &columns);
    for x in 1..=n {
        shares.set(0, x - 1, evaluate(&coefficients, x, p));
    }
    shares
}

/// With one share too few, try every candidate secret: each gives a different polynomial through the shares,
/// so each implies a different value for a share nobody has shown. All are equally possible.
fn guess(xs: &[i64], ys: &[i64], n: i64, p: i64, t: &Tracer) -> Option<i64> {
    let mut unseen = 1; // the first share not shown
    while unseen < n && xs.contains(&unseen) {
        unseen += 1;
    }
    t.note(format!(
        "Only {} shares. Try each possible secret s: the polynomial through (0, s) and the shares exists for every s. Below, the value it gives share {unseen}",
        xs.len()
    ));
    let mut labels = Vec::new();
    for s in 0..p {
        labels.push(s.to_string());
    }
    let mut implied = t.labelled_array(&format!("share {unseen} for each guess"), vec![0; p as usize], &labels);
    for s in 0..p {
        let mut with_x = vec![0];
        with_x.extend_from_slice(xs);
        let mut with_y = vec![s];
        with_y.extend_from_slice(ys);
        implied.set(s, interpolate(&with_x, &with_y, unseen, p, None));
    }
    t.note(format!(
        "Every guess fits, and each gives share {unseen} a different value: the {} shares say nothing at all about the secret",
        xs.len()
    ));
    None
}

/// Deal the shares, then try to rebuild the secret from the ones listed in `use`. Returns what was rebuilt,
/// or nothing if too few shares were used.
fn shamir(input: &Json, t: &Tracer) -> Option<i64> {
    let p = input["prime"].as_i64();
    let k = input["k"].as_i64();
    let n = input["n"].as_i64();
    let secret = input["secret"].as_i64();
    t.set("modulus", p);
    t.note(format!(
        "The secret, {secret}, is a0, the constant term of a polynomial of degree {} whose other coefficients are random. Share x is the polynomial's value at x, for x = 1 to {n}",
        k - 1
    ));
    let mut prng = Prng::new(input["seed"].as_u64());
    let mut shares = deal(secret, (k, n, p), &mut prng, t);
    let check = check_value(secret);
    t.set("check value", hex4(check));
    let used = input["use"].as_i64_vec();
    let mut xs = Vec::new();
    let mut ys = Vec::new();
    for &x in &used {
        let mut y = shares.value(0, x - 1);
        for bad in input["corrupt"].as_array() {
            if bad[0].as_i64() == x {
                y = bad[1].as_i64();
            }
        }
        shares.set(1, x - 1, y);
        if y != shares.value(0, x - 1) {
            shares.mark(1, x - 1, "target");
        }
        xs.push(x);
        ys.push(y);
    }
    if (used.len() as i64) < k {
        return guess(&xs, &ys, n, p, t);
    }
    let k = k as usize;
    let mut rows = Vec::new();
    for &x in &xs[..k] {
        rows.push(format!("share x={x}"));
    }
    let mut work = t.table("interpolation", &rows, &["x", "y", "numerator", "denominator", "inverse", "term"]);
    t.note(format!(
        "Any {k} shares fix the polynomial. Its value at x = 0 is the secret: Lagrange's formula with x = 0"
    ));
    for j in 0..k {
        work.set(j, X, xs[j]);
        work.set(j, Y, ys[j]);
    }
    xs.truncate(k);
    ys.truncate(k);
    let rebuilt = interpolate(&xs, &ys, 0, p, Some(&mut work));
    t.set("rebuilt secret", rebuilt);
    if check_value(rebuilt) == check {
        t.note(format!("The rebuilt secret is {rebuilt}, and its fingerprint matches the check value {}", hex4(check)));
    } else {
        t.note(format!(
            "The rebuilt secret is {rebuilt}, but its fingerprint is {}, not the published {}: some share is wrong. Interpolation alone cannot tell which",
            hex4(check_value(rebuilt)),
            hex4(check)
        ));
    }
    Some(rebuilt)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "Corrupted");
    shamir(input, t);
}

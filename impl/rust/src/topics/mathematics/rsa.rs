//! RSA, small enough to follow: make a key from two primes, then encrypt, decrypt and sign by raising numbers to powers modulo n.

use algoviz::prelude::*;

const P: usize = 0; // the columns of the key
const Q: usize = 1;
const N: usize = 2;
const PHI: usize = 3;
const E: usize = 4;
const D: usize = 5;
const QUOTIENT: usize = 0; // the columns of the Euclid table
const REMAINDER: usize = 1;
const MULTIPLE: usize = 2;

fn gcd(mut a: i64, mut b: i64) -> i64 {
    while b != 0 {
        let r = a % b;
        a = b;
        b = r;
    }
    a
}

/// How many divisions Euclid's algorithm makes for a and b, so that the table has a row for each.
fn count_divisions(mut a: i64, mut b: i64) -> usize {
    let mut count = 0;
    while b != 0 {
        let r = a % b;
        a = b;
        b = r;
        count += 1;
    }
    count
}

/// Return the d below phi with e·d leaving 1 when divided by phi, by the extended Euclidean algorithm.
/// e and phi must share no factor. Only the multiple of e is kept: every row has r ≡ e·y, modulo phi.
fn inverse(e: i64, phi: i64, t: &Tracer) -> i64 {
    let rows = count_divisions(phi, e) + 2;
    let row_labels: Vec<String> = (0..rows).map(|i| i.to_string()).collect();
    let mut table = t.table("euclid", &row_labels, &["q", "r", "y"]);
    let mut old_r = phi; // phi ≡ e·0
    let mut old_y = 0;
    table.set(0, REMAINDER, old_r);
    table.set(0, MULTIPLE, old_y);
    let mut r = e; // e ≡ e·1
    let mut y = 1;
    table.set(1, REMAINDER, r);
    table.set(1, MULTIPLE, y);
    let mut i = 1; // the row that holds r and y
    while r != 0 {
        let q = old_r / r;
        // The row before, minus q times this row: the congruence stays true.
        let next_r = old_r - q * r;
        old_r = r;
        r = next_r;
        let next_y = old_y - q * y;
        old_y = y;
        y = next_y;
        i += 1;
        table.set(i, QUOTIENT, q);
        table.set(i, REMAINDER, r);
        table.set(i, MULTIPLE, y);
    }
    // The last remainder before 0 is the common divisor, 1, so 1 ≡ e·old_y.
    table.mark(i - 1, REMAINDER, "path");
    table.mark(i - 1, MULTIPLE, "path");
    let mut d = old_y;
    if d < 0 {
        d += phi; // the same number modulo phi, brought into the range 0 to phi - 1
    }
    t.note(format!("{e} × {d} leaves 1 when divided by {phi}: d = {d}"));
    d
}

/// A key: the public key is n and e; the private key is n and d.
struct Key {
    table: TracedGrid,
    n: i64,
    e: i64,
    d: i64,
}

/// Make a key. p and q must be different odd primes with a product below 2^31. If e shares a
/// factor with (p - 1)(q - 1), the next odd numbers are tried.
fn make_key(p: i64, q: i64, mut e: i64, t: &Tracer) -> Key {
    let mut key = t.table("key", &["key"], &["p", "q", "n", "φ", "e", "d"]);
    key.set(0, P, p);
    key.set(0, Q, q);
    let n = p * q;
    key.set(0, N, n);
    let phi = (p - 1) * (q - 1); // how many numbers below n share no factor with n
    key.set(0, PHI, phi);
    t.note(format!("For every m below n and every k, m to the power k·{phi} + 1 leaves m when divided by n"));
    let mut common = gcd(e, phi);
    while common != 1 {
        t.note(format!("{e} and {phi} share the factor {common}, so {e} has no inverse modulo {phi}: try {}", e + 2));
        e += 2;
        common = gcd(e, phi);
    }
    key.set(0, E, e);
    let d = inverse(e, phi, t);
    key.set(0, D, d);
    // e·d = k·phi + 1, so raising to e and then to d gives back what was there.
    for column in [N, E] {
        key.mark(0, column, "done");
    }
    key.mark(0, D, "path");
    t.note(format!("Publish n = {n} and e = {e}; keep d secret. Without p and q, finding d means factoring n"));
    Key { table: key, n, e, d }
}

/// The bits of n as they are written in binary: the most significant first.
fn binary_digits(mut n: i64) -> Vec<i64> {
    let mut digits = vec![n % 2];
    n /= 2;
    while n > 0 {
        digits.push(n % 2);
        n /= 2;
    }
    digits.reverse();
    digits
}

/// Return base to the power exponent, modulo modulus, squaring once for each bit of the exponent.
/// The modulus must be below 2^31, so that every product is below 2^62.
fn power_mod(base: i64, exponent: i64, modulus: i64, name: &str, t: &Tracer) -> i64 {
    let digits = binary_digits(exponent);
    let places: Vec<String> = (0..digits.len()).rev().map(|k| k.to_string()).collect(); // the bit under k is worth 2^k
    let spec = Json::object(vec![
        ("values", Json::from(vec![Json::from(&digits)])),
        ("row_labels", Json::from(vec![name])),
        ("col_labels", Json::from(places)),
    ]);
    let bits = t.grid(&format!("bits of {name}"), &spec);
    let mut result = 1 % modulus;
    let mut square = base % modulus; // the base to the power 1, then 2, 4, 8, ...
    t.set("result", result);
    t.set("square", square);
    for i in (0..digits.len()).rev() {
        // from the least significant bit
        if bits.get(0, i) == 1 {
            result = result * square % modulus; // this power of two is part of the exponent
            bits.mark(0, i, "path");
            t.set("result", result);
        }
        if i > 0 {
            // after the last bit, another square would never be used
            square = square * square % modulus;
            t.set("square", square);
        }
    }
    t.set("square", Json::Null);
    t.set("result", Json::Null);
    result
}

pub fn run(input: &Json, t: &Tracer) {
    let p = input["p"].as_i64();
    let q = input["q"].as_i64();
    let key = make_key(p, q, input["e"].as_i64(), t);
    let e = key.e.to_string();
    let d = key.d.to_string();
    if input.contains("message") {
        let message = input["message"].as_i64();
        t.set("message", message);
        t.note(format!("Encrypt {message}: raise it to the power e = {e}, modulo n. Anyone with the public key can"));
        key.table.get(0, E);
        let cipher = power_mod(message, key.e, key.n, "e", t);
        t.set("ciphertext", cipher);
        t.note(format!("Decrypt {cipher}: raise it to the power d = {d}, modulo n. Only the holder of d can"));
        key.table.get(0, D);
        let plain = power_mod(cipher, key.d, key.n, "d", t);
        t.set("decrypted", plain);
        t.note(format!("{message} to the power e·d is {plain} again, modulo n: the message is back"));
    } else {
        let digest = input["digest"].as_i64();
        t.set("digest", digest);
        t.note(format!("Sign {digest}: raise it to the power d = {d}, modulo n. Only the holder of d can"));
        key.table.get(0, D);
        let signature = power_mod(digest, key.d, key.n, "d", t);
        t.set("signature", signature);
        t.note(format!("Check {signature}: raise it to the power e = {e}, modulo n. Anyone with the public key can"));
        key.table.get(0, E);
        let check = power_mod(signature, key.e, key.n, "e", t);
        t.set("checked", check);
        if check == digest {
            t.note(format!("The check gives {digest} back: the signature was made with d"));
        } else {
            t.note(format!("The check gives {check}, not {digest}: the signature is not valid"));
        }
    }
}

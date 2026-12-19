//! Diffie-Hellman key exchange, small enough to follow: two people agree on a secret number while everything they send is overheard.

use algoviz::prelude::*;

// the columns of the public table: what an eavesdropper sees
const P: usize = 0;
const G: usize = 1;
const A: usize = 2;
const B: usize = 3;
// the columns of the parties table
const SECRET: usize = 0;
const SENDS: usize = 1;
const RECEIVES: usize = 2;
const SHARED: usize = 3;
// its rows
const ALICE: usize = 0;
const BOB: usize = 1;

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

/// A table of the bits of an exponent, the most significant on the left.
fn bits_of(exponent: i64, name: &str, t: &Tracer) -> TracedGrid {
    let digits = binary_digits(exponent);
    let mut places = Vec::new(); // the bit under k is worth 2^k
    for k in (0..digits.len()).rev() {
        places.push(k.to_string());
    }
    t.grid(
        &format!("bits of {name}"),
        &Json::object(vec![
            ("values", Json::from(vec![Json::from(digits)])),
            ("row_labels", Json::from([name])),
            ("col_labels", Json::from(places)),
        ]),
    )
}

/// Return base to the power whose bits are in the table, modulo modulus, squaring once for each bit.
/// The modulus must be below 2^31, so that every product is below 2^62.
fn power_mod(base: i64, bits: &TracedGrid, modulus: i64, t: &Tracer) -> i64 {
    let count = bits.cols();
    for i in 0..count {
        if bits.value(0, i) == 1 {
            bits.mark(0, i, "idle"); // clear the marks left by an earlier use of the same exponent
        }
    }
    let mut result = 1 % modulus;
    let mut square = base % modulus; // the base to the power 1, then 2, 4, 8, ...
    t.set("result", result);
    t.set("square", square);
    for i in (0..count).rev() {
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

/// The table of what was sent in the open, and the shared secret.
struct Exchange {
    public_table: TracedGrid,
    #[allow(dead_code)]
    secret: i64,
}

/// Run the exchange. p is a prime below 2^31, g a number from 2 to p - 1, and a and b the secret exponents,
/// from 1 to p - 2.
fn exchange(p: i64, g: i64, a: i64, b: i64, t: &Tracer) -> Exchange {
    let mut public_table = t.table("public", &["sent"], &["p", "g", "A", "B"]);
    public_table.set(0, P, p);
    public_table.set(0, G, g);
    let mut parties = t.table("parties", &["Alice", "Bob"], &["secret", "sends", "receives", "shared"]);
    parties.set(ALICE, SECRET, a);
    parties.set(BOB, SECRET, b);
    let bits_a = bits_of(a, "a", t);
    let bits_b = bits_of(b, "b", t);

    t.note("Alice sends A = g^a mod p. Working back from A to a is the discrete logarithm problem");
    let a_public = power_mod(g, &bits_a, p, t);
    parties.set(ALICE, SENDS, a_public);
    public_table.set(0, A, a_public);
    t.note("Bob sends B = g^b mod p");
    let b_public = power_mod(g, &bits_b, p, t);
    parties.set(BOB, SENDS, b_public);
    public_table.set(0, B, b_public);

    parties.set(ALICE, RECEIVES, b_public);
    parties.set(BOB, RECEIVES, a_public);
    t.note("Alice raises B to her secret a: (g^b)^a = g^(a·b)");
    let alice_secret = power_mod(b_public, &bits_a, p, t);
    parties.set(ALICE, SHARED, alice_secret);
    t.note("Bob raises A to his secret b: (g^a)^b = g^(a·b), the same number");
    let bob_secret = power_mod(a_public, &bits_b, p, t);
    parties.set(BOB, SHARED, bob_secret);
    parties.mark(ALICE, SHARED, "path");
    parties.mark(BOB, SHARED, "path");
    Exchange { public_table, secret: alice_secret }
}

/// Find the shared secret from the public numbers alone, by trying every exponent x until g^x = A. Only for a small p.
fn eavesdrop(public_table: &TracedGrid, t: &Tracer) -> i64 {
    let p = public_table.get(0, P);
    let g = public_table.get(0, G);
    let a_public = public_table.get(0, A);
    t.note(format!("An eavesdropper has p, g, A and B. Try g^x for x = 1, 2, 3, ... until it equals A = {a_public}"));
    let mut exponents = Vec::new();
    for x in 1..p {
        exponents.push(x.to_string());
    }
    let mut tries = t.table("g^x", &["g^x"], &exponents);
    let mut value: i64 = 1;
    let mut x: i64 = 0;
    loop {
        // A is a power of g, and g^(p - 1) = 1, so this stops by x = p - 1
        x += 1;
        value = value * g % p;
        tries.set(0, x - 1, value);
        if value == a_public {
            break;
        }
    }
    tries.mark(0, x - 1, "target");
    t.note(format!("g^{x} = A, so {x} does the work of Alice's secret: raise B to it"));
    let b_public = public_table.get(0, B);
    let bits_x = bits_of(x, "x", t);
    let secret = power_mod(b_public, &bits_x, p, t);
    t.set("overheard secret", secret);
    secret
}

pub fn run(input: &Json, t: &Tracer) {
    let done = exchange(input["p"].as_i64(), input["g"].as_i64(), input["a"].as_i64(), input["b"].as_i64(), t);
    if input.contains("eavesdrop") && input["eavesdrop"].as_bool() {
        eavesdrop(&done.public_table, t);
    }
}

//! The Miller-Rabin primality test: look for a base whose powers prove that n is composite.

use algoviz::prelude::*;

const BASES: [i64; 4] = [2, 3, 5, 7]; // no composite below 3,215,031,751 fools all four

/// base to the power exponent, modulo modulus, by repeated squaring. The modulus is from 2 to 2^31 - 1.
fn power_mod(base: i64, mut exponent: i64, modulus: i64) -> i64 {
    let mut result = 1;
    let mut square = base % modulus;
    while exponent > 0 {
        if exponent % 2 == 1 {
            result = result * square % modulus;
        }
        square = square * square % modulus;
        exponent /= 2;
    }
    result
}

/// Is n prime? n must be below 2^31, so that a product of two remainders fits in 64 bits.
fn is_prime(n: i64, t: &Tracer) -> bool {
    let number = n.to_string();
    if n < 2 {
        t.note(format!("{number} is below 2, and the primes start at 2"));
        return false;
    }
    if n % 2 == 0 {
        t.note(if n == 2 { "2 is the only even prime".to_string() } else { format!("{number} is even: 2 divides it") });
        return n == 2;
    }

    // Write n - 1 as d times a power of two, with d odd.
    let mut d = n - 1;
    let mut s = 0;
    t.set("d", d);
    t.set("s", s);
    while d % 2 == 0 {
        d /= 2;
        s += 1;
        t.set("d", d);
        t.set("s", s);
    }
    let odd = d.to_string();
    t.note(format!("{number} − 1 = {odd} × {}, and {odd} is odd", 1i64 << s));

    let mut bases = Vec::new();
    let mut base_labels = Vec::new();
    let mut exponents = Vec::new();
    for a in BASES {
        if a < n {
            bases.push(a);
            base_labels.push(a.to_string());
        }
    }
    for r in 0..s {
        exponents.push((d << r).to_string()); // d, 2d, 4d, ... up to (n - 1) / 2
    }
    let mut powers = t.table("powers", &base_labels, &exponents); // powers[a][e] = a^e mod n
    let mut witnesses = t.list::<i64>("witnesses");
    for row in 0..bases.len() {
        let mut x = power_mod(bases[row], d, n);
        powers.set(row, 0, x);
        let mut column = 0;
        let mut passed = x == 1 || x == n - 1;
        while !passed && column < s - 1 {
            x = x * x % n; // the next power in the row is the square of this one
            column += 1;
            powers.set(row, column, x);
            passed = x == n - 1;
        }
        if passed {
            powers.mark(row, column, "done"); // a prime would do this too: the base says nothing against n
        } else {
            powers.mark(row, column, "rejected"); // no prime leaves such a row: n is composite
            witnesses.append(bases[row]);
        }
    }

    let prime = witnesses.size() == 0;
    t.set("prime", if prime { "yes" } else { "no" });
    if prime {
        t.note(format!(
            "No base is a witness, and no composite below 3,215,031,751 fools all of 2, 3, 5 and 7: {number} is prime"
        ));
    } else {
        t.note(format!("One witness is proof enough: {number} is composite"));
    }
    prime
}

pub fn run(input: &Json, t: &Tracer) {
    is_prime(input["n"].as_i64(), t);
}

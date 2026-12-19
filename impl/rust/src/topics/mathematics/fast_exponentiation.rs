//! Fast exponentiation: raise a number to a large power, modulo m, by squaring instead of multiplying one at a time.

use algoviz::prelude::*;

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

/// Return base to the power exponent, modulo modulus. The modulus must be below 2^31.
fn power_mod(base: i64, exponent: i64, modulus: i64, t: &Tracer) -> i64 {
    let bits = t.array("bits", binary_digits(exponent));
    // Two numbers below 2^31 have a product below 2^62, which 64 bits hold.
    let mut result = 1 % modulus;
    let mut square = base % modulus; // the base to the power 1, then 2, 4, 8, ...: squared once for each bit
    let mut multiplications = 0;
    t.set("result", result);
    t.set("square", square);
    for i in (0..bits.size()).rev() {
        // from the least significant bit
        bits.range("bits left", 0, i);
        if bits.get(i) == 1 {
            result = result * square % modulus; // this power of two is part of the exponent
            multiplications += 1;
            bits.mark(i, "path");
            t.set("result", result);
        }
        if i > 0 {
            // after the last bit, another square would never be used
            square = square * square % modulus;
            multiplications += 1;
            t.set("square", square);
        }
    }
    bits.range("bits left", 0, -1);
    t.set("multiplications", multiplications);
    t.note(format!("Multiplying by the base one step at a time would take {} multiplications", (exponent - 1).max(0)));
    result
}

pub fn run(input: &Json, t: &Tracer) {
    power_mod(input["base"].as_i64(), input["exponent"].as_i64(), input["modulus"].as_i64(), t);
}

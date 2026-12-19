//! Euclid's algorithm: the greatest common divisor of two numbers, by taking remainders.

use algoviz::prelude::*;

/// How many divisions the algorithm makes for a and b, so that the picture has a place for each remainder.
fn count_divisions(mut a: i64, mut b: i64) -> usize {
    let mut count = 0;
    while b != 0 {
        let remainder = a % b;
        a = b;
        b = remainder;
        count += 1;
    }
    count
}

/// Return the largest number that divides both a and b. Neither may be negative.
fn gcd(mut a: i64, mut b: i64, t: &Tracer) -> i64 {
    // The picture: a, then b, then every remainder. Each is the remainder of the two before it.
    let mut numbers = vec![0; 2 + count_divisions(a, b)];
    numbers[0] = a;
    numbers[1] = b;
    let mut remainders = t.array("remainders", numbers);
    let mut i: i64 = 1; // remainders[i - 1] is a and remainders[i] is b
    remainders.range("current pair", i - 1, i);
    t.set("a", a);
    t.set("b", b);
    while b != 0 {
        let remainder = a % b; // whatever divides both a and b divides a % b too, and the other way round
        a = b;
        b = remainder;
        i += 1;
        remainders.set(i, b);
        remainders.range("current pair", i - 1, i);
        t.set("a", a);
        t.set("b", b);
    }
    remainders.range("current pair", 0, -1);
    remainders.mark(i - 1, "path"); // the last remainder that is not zero
    t.set("gcd", a);
    a
}

pub fn run(input: &Json, t: &Tracer) {
    gcd(input["a"].as_i64(), input["b"].as_i64(), t);
}

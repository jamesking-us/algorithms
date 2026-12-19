//! Sieve of Eratosthenes: find every prime up to n by crossing out the multiples of each prime.

use algoviz::prelude::*;

/// Return the primes up to n. The table shows 1..n in reading order, with 1 left blank.
fn sieve_of_eratosthenes(numbers: &TracedGrid, t: &Tracer, n: usize) -> Vec<usize> {
    let mut crossed_out = vec![false; n + 1];
    let mut primes = Vec::new();
    for p in 2..=n {
        if crossed_out[p] {
            continue; // p is a multiple of a smaller prime
        }
        primes.push(p);
        t.set("p", p);
        numbers.mark_cell(p - 1, "done"); // nothing smaller divides p: it is prime
        let mut multiple = p * p;
        while multiple <= n {
            // smaller multiples have a smaller prime factor
            crossed_out[multiple] = true;
            numbers.mark_cell(multiple - 1, "rejected");
            multiple += p;
        }
    }
    primes
}

pub fn run(input: &Json, t: &Tracer) {
    let numbers = t.grid("numbers", &input["numbers"]);
    sieve_of_eratosthenes(&numbers, t, input["n"].as_usize());
}

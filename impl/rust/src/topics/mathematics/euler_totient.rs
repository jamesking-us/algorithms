//! Euler's totient: φ(n) counts the numbers from 1 to n that share no factor with n. Found for one number from its
//! prime factors, and for every number up to a limit by a sieve that applies the same formula to all of them at once.

use algoviz::prelude::*;

const PRIME: usize = 0; // the columns of the factor table
const POWER: usize = 1;
const PHI: usize = 2;
const WIDTH: usize = 10; // numbers per row of the sieve table, so that k sits in row k / 10, column k % 10

/// How many different primes divide n, so that the factor table has a row for each.
fn count_prime_factors(mut n: i64) -> usize {
    let mut count = 0;
    let mut p = 2;
    while p * p <= n {
        if n % p == 0 {
            count += 1;
            while n % p == 0 {
                n /= p;
            }
        }
        p += 1;
    }
    count + if n > 1 { 1 } else { 0 }
}

/// Return φ(n) from the prime factors of n, found by trial division: φ(n) = n · (1 - 1/p) for each prime p dividing n.
/// n must be from 1 to 2^31 - 1.
fn totient(n: i64, t: &Tracer) -> i64 {
    let rows = count_prime_factors(n);
    let mut row_labels = vec!["start".to_string()];
    for i in 0..rows {
        row_labels.push((i + 1).to_string());
    }
    let mut table = t.table(&format!("factors of {n}"), &row_labels, &["p", "power", "φ"]);
    let mut phi = n; // start from all n numbers, then strike out the multiples of each prime factor in turn
    table.set(0, PHI, phi);
    let mut row = 0;
    let mut rest = n; // what is left of n once the primes found so far are divided out
    let mut prime = 2;
    while prime * prime <= rest {
        // a composite rest has a prime factor no larger than its square root
        if rest % prime == 0 {
            let mut power = 0;
            while rest % prime == 0 {
                rest /= prime;
                power += 1;
            }
            phi = phi / prime * (prime - 1); // one number in every p is a multiple of p: keep the other p - 1
            row += 1;
            table.set(row, PRIME, prime);
            table.set(row, POWER, power);
            table.set(row, PHI, phi);
        }
        prime += 1;
    }
    if rest > 1 {
        // what is left has no factor up to its square root: it is a prime
        phi = phi / rest * (rest - 1);
        row += 1;
        table.set(row, PRIME, rest);
        table.set(row, POWER, 1);
        table.set(row, PHI, phi);
    }
    table.mark(row, PHI, "path");
    t.note(format!("φ({n}) = {phi}: that many numbers from 1 to {n} share no factor with it"));
    phi
}

/// The numbers 0..n, ten to a row, as the starting values phi[k] = k; 0, which has no φ, is left blank.
fn sieve_table(n: usize) -> Json {
    let mut numbers = Vec::new();
    for k in 0..=n {
        numbers.push(if k >= 1 { Json::from(k) } else { Json::Null });
    }
    while numbers.len() % WIDTH != 0 {
        numbers.push(Json::Null);
    }
    let mut rows = Vec::new();
    let mut row_labels = Vec::new();
    for k in (0..numbers.len()).step_by(WIDTH) {
        rows.push(Json::from(numbers[k..k + WIDTH].to_vec()));
        row_labels.push(Json::from(k.to_string()));
    }
    let col_labels: Vec<Json> = (0..WIDTH).map(|c| Json::from(format!("+{c}"))).collect();
    Json::object(vec![
        ("values", Json::from(rows)),
        ("row_labels", Json::from(row_labels)),
        ("col_labels", Json::from(col_labels)),
    ])
}

/// Turn phi[k] = k into φ(k) for every k up to n: each prime p multiplies all of its multiples by (1 - 1/p).
fn totient_sieve(phi: &mut TracedGrid, n: usize, t: &Tracer) {
    for p in 2..=n {
        if phi.get(phi.row(p), phi.col(p)) != p as i64 {
            continue; // a smaller prime has already changed it, so p is not prime
        }
        t.set("p", p);
        phi.mark_cell(p, "done"); // untouched by every smaller prime: p is prime
        for multiple in (p..=n).step_by(p) {
            let value = phi.get(phi.row(multiple), phi.col(multiple));
            phi.set_cell(multiple, value / p as i64 * (p as i64 - 1)); // exact: only smaller primes have divided it, so p still does
        }
    }
    t.set("p", Json::Null);
}

pub fn run(input: &Json, t: &Tracer) {
    let number = input["number"].as_i64();
    totient(number, t);
    let n = input["n"].as_usize();
    let mut phi = t.grid("phi", &sieve_table(n));
    t.note(format!("Now every number up to {n} at once: phi[k] starts at k, found at row label + column label"));
    totient_sieve(&mut phi, n, t);
    if number <= n as i64 {
        phi.mark_cell(number, "target");
        let value = phi.get(phi.row(number), phi.col(number));
        t.note(format!("The sieve agrees: phi[{number}] = {value}"));
    }
}

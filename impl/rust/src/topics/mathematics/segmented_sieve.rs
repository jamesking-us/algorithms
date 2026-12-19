//! Segmented sieve: find the primes from low to high one block at a time, crossing out multiples of the primes up to √high.

use algoviz::prelude::*;

/// The largest r with r·r <= n, by Newton's method in whole numbers. No floating point, so no rounding error.
fn integer_square_root(n: i64) -> i64 {
    if n < 2 {
        return n;
    }
    let mut x = n;
    let mut y = (x + 1) / 2;
    while y < x {
        // each step comes down towards √n and stops at the first estimate that does not decrease
        x = y;
        y = (x + n / x) / 2;
    }
    x
}

/// The numbers first..last in reading order, `width` to a row; 0 and 1, which are not prime, are left blank.
fn number_table(first: i64, last: i64, width: usize) -> Json {
    let mut numbers = Vec::new();
    for k in first..=last {
        numbers.push(if k >= 2 { Json::from(k) } else { Json::Null });
    }
    while numbers.len() % width != 0 {
        numbers.push(Json::Null);
    }
    let mut rows = Vec::new();
    for k in (0..numbers.len()).step_by(width) {
        rows.push(Json::from(numbers[k..k + width].to_vec()));
    }
    Json::object(vec![("values", Json::from(rows))])
}

/// The primes up to limit, by the ordinary sieve of Eratosthenes.
fn base_primes(limit: i64, t: &Tracer) -> Vec<i64> {
    let shown = limit.max(1); // the table has at least one cell, for 1
    let base = t.grid("base", &number_table(1, shown, shown.min(10) as usize));
    let mut crossed_out = vec![false; limit as usize + 1];
    let mut primes = Vec::new();
    for p in 2..=limit {
        if crossed_out[p as usize] {
            continue;
        }
        primes.push(p);
        base.mark_cell(p - 1, "done");
        let mut multiple = p * p;
        while multiple <= limit {
            crossed_out[multiple as usize] = true;
            base.mark_cell(multiple - 1, "rejected");
            multiple += p;
        }
    }
    primes
}

/// Return the primes from low to high, sieving `block` numbers at a time. 0 <= low <= high < 2^31.
fn segmented_sieve(low: i64, high: i64, block: i64, t: &Tracer) -> Vec<i64> {
    let limit = integer_square_root(high); // a composite up to high has a prime factor no larger than this
    t.set("√high", limit);
    let primes = base_primes(limit, t);
    let segments = t.grid("segments", &number_table(low, high, block as usize));
    let mut found = Vec::new();
    let mut lo = low;
    while lo <= high {
        let hi = (lo + block - 1).min(high);
        t.enter("segment", &[("lo", lo.into()), ("hi", hi.into())]);
        let mut crossed_out = vec![false; (hi - lo + 1) as usize]; // memory for one block only
        for &p in &primes {
            if p * p > hi {
                break; // this prime, and every later one, has no composite multiple to cross out here
            }
            // The first multiple of p in the block, but never p itself.
            let first = (p * p).max((lo + p - 1) / p * p);
            t.set("p", p);
            t.set("first multiple", first);
            let mut multiple = first;
            while multiple <= hi {
                crossed_out[(multiple - lo) as usize] = true;
                segments.mark_cell(multiple - low, "rejected");
                multiple += p;
            }
        }
        for k in lo..=hi {
            if k >= 2 && !crossed_out[(k - lo) as usize] {
                found.push(k);
                segments.mark_cell(k - low, "done");
            }
        }
        t.set("p", Json::Null);
        t.set("first multiple", Json::Null);
        t.exit();
        lo += block;
    }
    t.note(format!(
        "{} primes from {low} to {high}, using {} base primes and {block} flags at a time",
        found.len(),
        primes.len()
    ));
    found
}

pub fn run(input: &Json, t: &Tracer) {
    segmented_sieve(input["low"].as_i64(), input["high"].as_i64(), input["block"].as_i64(), t);
}

//! Linear sieve (Euler's sieve): find every prime up to n, crossing out each composite exactly once.
//!
//! Every composite c is p·i for exactly one pair in which p is the smallest prime factor of c. The sieve
//! visits each i in turn and crosses out p·i for the primes p found so far, stopping at the first p that
//! divides i: beyond it, p·i would have a smaller prime factor than p, and some other i will cross it out.
//! Each number's smallest prime factor is recorded on the way.

use algoviz::prelude::*;

/// Return the primes up to n. Both tables show 1..n in reading order, with 1 left blank; factors
/// receives the smallest prime factor of every number, and primes fills from the left.
fn linear_sieve(
    numbers: &TracedGrid,
    factors: &mut TracedGrid,
    primes: &mut TracedArray,
    t: &Tracer,
    n: usize,
) -> Vec<i64> {
    let mut smallest = vec![0; n + 1]; // 0: not crossed out yet
    let mut found = 0;
    let mut crossings = 0;
    for i in 2..=n {
        if smallest[i] == 0 {
            // nothing crossed i out: it is prime
            smallest[i] = i;
            numbers.mark_cell(i - 1, "done");
            factors.set_cell(i - 1, i);
            primes.set(found, i);
            found += 1;
        }
        numbers.mark_cell(i - 1, "active");
        let mut stopped_at = None;
        for k in 0..found {
            let p = primes.get(k) as usize;
            if p * i > n {
                break; // every later product is larger still
            }
            smallest[p * i] = p; // p is no larger than the smallest prime factor of i, so it is that of p·i
            crossings += 1;
            numbers.mark_cell(p * i - 1, "rejected");
            factors.set_cell(p * i - 1, p);
            if i % p == 0 {
                stopped_at = Some(k);
                primes.mark(k, "pivot");
                break; // a larger prime q would give q·i, whose smallest factor is p, not q
            }
        }
        if let Some(k) = stopped_at {
            primes.mark(k, "idle");
        }
        numbers.mark_cell(i - 1, if smallest[i] == i { "done" } else { "rejected" });
    }
    t.note(format!(
        "{found} primes, and {crossings} crossings for the {} composites: each crossed out once",
        n as i64 - 1 - found as i64
    ));
    let mut result = Vec::new();
    for k in 0..found {
        result.push(primes.peek(k));
    }
    result
}

/// For comparison: run the sieve of Eratosthenes, counting in times how often each number is crossed out.
fn eratosthenes_crossings(times: &mut TracedGrid, t: &Tracer, n: usize) -> i64 {
    let mut crossed = vec![0; n + 1];
    let mut total = 0;
    for p in 2..=n {
        if crossed[p] > 0 {
            continue;
        }
        t.set("p", p);
        let mut multiple = p * p;
        while multiple <= n {
            // every prime crosses out all its multiples
            crossed[multiple] += 1;
            total += 1;
            times.set_cell(multiple - 1, crossed[multiple]);
            if crossed[multiple] > 1 {
                times.mark_cell(multiple - 1, "frontier"); // crossed out again
            }
            multiple += p;
        }
    }
    t.note(format!("Eratosthenes crosses out {total} times: numbers with several prime factors are hit once by each"));
    total
}

/// How many primes there are up to n, so that the primes array has a slot for each.
fn prime_count(n: usize) -> usize {
    let mut composite = vec![false; n + 1];
    let mut count = 0;
    for i in 2..=n {
        if !composite[i] {
            count += 1;
            let mut multiple = i * i;
            while multiple <= n {
                composite[multiple] = true;
                multiple += i;
            }
        }
    }
    count
}

/// 1..n in rows of the given width, with 1 left blank.
fn layout(n: usize, columns: usize) -> Json {
    let mut rows = Vec::new();
    let mut start = 1;
    while start <= n {
        let mut row = Vec::new();
        for value in start..start + columns {
            if value > 1 && value <= n {
                row.push(Json::from(value));
            } else {
                row.push(Json::Null); // 1, and the cells after n, are left blank
            }
        }
        rows.push(Json::Array(row));
        start += columns;
    }
    Json::Array(rows)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("pivot", "Divides i");
    let n = input["n"].as_usize();
    let columns = input["columns"].as_usize();
    let numbers = t.grid("numbers", &Json::object(vec![("values", layout(n, columns))]));
    let mut row_labels = Vec::new();
    for r in 0..n.div_ceil(columns) {
        row_labels.push((r * columns).to_string());
    }
    let mut col_labels = Vec::new();
    for c in 0..columns {
        col_labels.push((c + 1).to_string()); // the number in a cell is its row label plus its column label
    }
    let mut factors = t.table("smallest factor", &row_labels, &col_labels);
    let mut primes = t.array("primes", vec![0; prime_count(n)]);
    primes.extent(0, primes.size());
    linear_sieve(&numbers, &mut factors, &mut primes, t, n);
    if input.contains("compare") && input["compare"].as_bool() {
        t.legend("frontier", "Crossed again");
        let mut times = t.table("Eratosthenes crossings", &row_labels, &col_labels);
        eratosthenes_crossings(&mut times, t, n);
    }
}

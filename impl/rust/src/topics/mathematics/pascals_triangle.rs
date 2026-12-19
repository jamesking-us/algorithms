//! Pascal's triangle: each row of binomial coefficients is built from the row above, every entry the sum of the two above it.

use algoviz::prelude::*;

/// Fill a table with rows 0 to rows - 1 of the triangle: row n, column k holds C(n, k), the ways to choose k of n.
/// rows must be at most 32, so that every entry is below 2^31.
fn build(rows: usize, t: &Tracer) -> TracedGrid {
    let labels: Vec<String> = (0..rows).map(|k| k.to_string()).collect();
    let mut triangle = t.table("triangle", &labels, &labels);
    for n in 0..rows {
        triangle.set(n, 0, 1); // one way to choose nothing
        for k in 1..n {
            // Choose k of n: either the last item is left out (k of the n - 1 others) or it is taken (k - 1 of them).
            let left = triangle.get(n - 1, k - 1);
            let right = triangle.get(n - 1, k);
            triangle.set(n, k, left + right);
        }
        if n > 0 {
            triangle.set(n, n, 1); // one way to choose everything
        }
    }
    triangle
}

/// Add up each row into a table beside the triangle: row n sums to 2^n.
fn row_sums(triangle: &TracedGrid, t: &Tracer) -> Vec<i64> {
    let rows = triangle.rows();
    let labels: Vec<String> = (0..rows).map(|n| n.to_string()).collect();
    let mut sums = t.table("row sums", &labels, &["sum"]);
    let mut totals = Vec::new();
    for n in 0..rows {
        let mut total = 0;
        for k in 0..=n {
            total += triangle.get(n, k);
        }
        sums.set(n, 0, total);
        totals.push(total);
    }
    t.note(format!(
        "Every row sums to a power of two: row {} gives {}, the number of subsets of {} things",
        rows - 1,
        totals.last().unwrap(),
        rows - 1
    ));
    totals
}

/// Add column `column` from its first entry down to row `last`; the total is the entry below and to the right.
fn hockey_stick(triangle: &TracedGrid, column: usize, last: usize, t: &Tracer) -> i64 {
    let mut total = 0;
    for n in column..=last {
        triangle.mark(n, column, "path");
        total += triangle.get(n, column);
        t.set("total", total);
    }
    triangle.mark(last + 1, column + 1, "target");
    let below = triangle.get(last + 1, column + 1);
    t.note(format!(
        "C({column}, {column}) + … + C({last}, {column}) = {total} = C({}, {}): the hockey stick",
        last + 1,
        column + 1
    ));
    below
}

/// Add the entries on each shallow diagonal, n + k = d, going up and to the right: the totals are Fibonacci numbers.
fn shallow_diagonals(triangle: &TracedGrid, t: &Tracer) -> Vec<i64> {
    let rows = triangle.rows();
    let labels: Vec<String> = (0..rows).map(|d| d.to_string()).collect();
    let mut sums = t.table("diagonal sums", &labels, &["sum"]);
    let mut totals = Vec::new();
    for d in 0..rows {
        let mut total = 0;
        for k in 0..=d / 2 {
            // row d - k, column k: below the end of the row while k <= d - k
            triangle.mark(d - k, k, "active");
            total += triangle.get(d - k, k);
        }
        sums.set(d, 0, total);
        totals.push(total);
        for k in 0..=d / 2 {
            triangle.mark(d - k, k, "idle");
        }
    }
    let listed = totals.iter().map(|x| x.to_string()).collect::<Vec<_>>().join(", ");
    t.note(format!("Each diagonal sum is the sum of the two before it: {listed}"));
    totals
}

/// Mark the odd entries. Taken modulo 2, the triangle draws Sierpiński's triangle.
fn odd_entries(triangle: &TracedGrid, t: &Tracer) -> usize {
    let mut count = 0;
    for n in 0..triangle.rows() {
        for k in 0..=n {
            if triangle.value(n, k) % 2 == 1 {
                // every entry was just written: look without reading it again
                triangle.mark(n, k, "done");
                count += 1;
            }
        }
    }
    t.note(format!(
        "{count} of the entries are odd: modulo 2, each row is the one above added to itself shifted by one"
    ));
    count
}

pub fn run(input: &Json, t: &Tracer) {
    let triangle = build(input["rows"].as_usize(), t);
    let show = input["show"].as_str();
    if show == "row-sums" {
        row_sums(&triangle, t);
    } else if show == "hockey-stick" {
        hockey_stick(&triangle, input["column"].as_usize(), input["last"].as_usize(), t);
    } else if show == "diagonals" {
        shallow_diagonals(&triangle, t);
    } else {
        odd_entries(&triangle, t);
    }
}

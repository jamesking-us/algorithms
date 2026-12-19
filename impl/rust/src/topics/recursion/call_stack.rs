//! Recursion and the call stack: two small recursive functions, watched one call at a time.

use algoviz::prelude::*;

/// n! is n times (n - 1)!, and 0! is 1. results[k] shows what the call for k returned.
fn factorial(n: i64, results: &mut TracedArray, t: &Tracer) -> i64 {
    t.enter("factorial", &[("n", n.into())]);
    results.pointer("n", n);
    let result = if n == 0 {
        1 // the base case: no further call
    } else {
        let smaller = factorial(n - 1, results, t);
        results.pointer("n", n);
        n * smaller // this multiplication had to wait for the call to return
    };
    results.set(n, result);
    t.exit();
    result
}

/// The sum of values[i], values[i + 1], ... to the end. sums[k] shows what the call for k returned.
fn sum_from(values: &TracedArray, i: usize, sums: &mut TracedArray, t: &Tracer) -> i64 {
    t.enter("sum_from", &[("i", i.into())]);
    sums.pointer("i", i);
    let result = if i == values.size() {
        0 // the base case: nothing is left to add
    } else {
        let first = values.get(i);
        let rest = sum_from(values, i + 1, sums, t);
        sums.pointer("i", i);
        first + rest // this addition had to wait for the call to return
    };
    sums.set(i, result);
    t.exit();
    result
}

pub fn run(input: &Json, t: &Tracer) {
    if input.contains("n") {
        let n = input["n"].as_i64();
        let mut results = t.array("results", vec![0; (n + 1) as usize]);
        let answer = factorial(n, &mut results, t);
        t.set("factorial", answer);
    }
    if input.contains("values") {
        let values = t.array("values", input["values"].as_i64_vec());
        let mut sums = t.array("sums", vec![0; values.size() + 1]);
        let answer = sum_from(&values, 0, &mut sums, t);
        t.set("sum", answer);
    }
}

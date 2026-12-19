//! Fibonacci three ways: plain recursion, recursion with a memo, and a table filled bottom-up.

use algoviz::prelude::*;

const UNKNOWN: i64 = -1; // a memo slot whose answer has not been computed yet

/// Follow the definition directly. Nothing is remembered, so subproblems are solved repeatedly.
fn fib_naive(n: i64, calls: &mut TracedArray, t: &Tracer) -> i64 {
    t.enter("fib", &[("n", n.into())]);
    calls.set(n, calls.values()[n as usize] + 1); // tally how often each subproblem is solved
    let result = if n < 2 {
        n
    } else {
        let a = fib_naive(n - 1, calls, t);
        let b = fib_naive(n - 2, calls, t);
        a + b
    };
    t.exit();
    result
}

/// The same recursion, but each answer is written in the memo and looked up from then on.
fn fib_memo(n: i64, memo: &mut TracedArray, t: &Tracer) -> i64 {
    t.enter("fib_memo", &[("n", n.into())]);
    let mut result = memo.get(n);
    if result == UNKNOWN {
        if n < 2 {
            result = n;
        } else {
            let a = fib_memo(n - 1, memo, t);
            let b = fib_memo(n - 2, memo, t);
            result = a + b;
        }
        memo.set(n, result);
    }
    t.exit();
    result
}

/// No recursion: fill the table from the smallest subproblems upwards.
fn fib_table(n: i64, t: &Tracer) -> i64 {
    let mut table = t.array("table", vec![0; n as usize + 1]);
    table.set(0, 0);
    if n >= 1 {
        table.set(1, 1);
    }
    for i in 2..=n {
        let a = table.get(i - 1);
        let b = table.get(i - 2);
        table.set(i, a + b);
    }
    let answer = table.get(n);
    table.mark(n, "path");
    answer
}

pub fn run(input: &Json, t: &Tracer) {
    let n = input["n"].as_i64();
    let mut calls = t.array("calls", vec![0; n as usize + 1]);
    fib_naive(n, &mut calls, t);
    t.note("Plain recursion is done. Next: the same recursion, but every answer is kept in a memo.");
    let mut memo = t.array("memo", vec![UNKNOWN; n as usize + 1]);
    fib_memo(n, &mut memo, t);
    t.note("Last: no recursion at all. Fill a table from the smallest subproblem up.");
    let answer = fib_table(n, t);
    t.set("answer", answer);
}

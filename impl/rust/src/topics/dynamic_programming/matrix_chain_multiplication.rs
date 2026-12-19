//! Matrix-chain multiplication: the order of multiplying a chain of matrices that costs least.

use algoviz::prelude::*;

/// Mark the subchains that the best order multiplies, and write that order with brackets.
fn parenthesize(dp: &TracedGrid, split: &[Vec<usize>], names: &[String], i: usize, j: usize) -> String {
    if i == j {
        return names[i].clone();
    }
    dp.mark(i, j, "path");
    let k = split[i][j];
    let left = parenthesize(dp, split, names, i, k);
    let right = parenthesize(dp, split, names, k + 1, j);
    format!("({left} {right})")
}

/// Matrix k (counting from 0) has dims[k] rows and dims[k + 1] columns.
///
/// Return the fewest scalar multiplications that multiply the whole chain, and an order
/// that achieves it, written with brackets.
fn matrix_chain(dims: &[i64], t: &Tracer) -> (i64, String) {
    let n = dims.len() - 1;
    let mut names = Vec::new();
    let mut row_labels = Vec::new();
    for k in 0..n {
        names.push(((b'A' + k as u8) as char).to_string()); // the matrices are called A, B, C, ...
        row_labels.push(format!("{} {}x{}", names[k], dims[k], dims[k + 1]));
    }
    let mut dp = t.table("dp", &row_labels, &names); // dp[i][j]: the cheapest way to multiply matrices i..j
    // Where that cheapest way makes its last multiplication.
    let mut split = vec![vec![0usize; n]; n];
    for i in 0..n {
        dp.set(i, i, 0); // a single matrix needs no multiplication
    }

    for length in 2..=n {
        t.set("chain length", length);
        let mut i = 0;
        while i + length <= n {
            let j = i + length - 1;
            let mut best = -1;
            for k in i..j {
                let left = dp.get(i, k);
                let right = dp.get(k + 1, j);
                let cost = left + right + dims[i] * dims[k + 1] * dims[j + 1];
                if best == -1 || cost < best {
                    best = cost;
                    split[i][j] = k;
                }
            }
            dp.set(i, j, best);
            i += 1;
        }
    }
    let cheapest = dp.value(0, n - 1);
    t.set("cost", cheapest);
    let order = parenthesize(&dp, &split, &names, 0, n - 1);
    t.set("order", order.as_str());
    (cheapest, order)
}

pub fn run(input: &Json, t: &Tracer) {
    matrix_chain(&input["dims"].as_i64_vec(), t);
}

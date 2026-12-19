//! Matrix exponentiation: the nth Fibonacci number from the nth power of a 2 × 2 matrix, found by repeated squaring.

use algoviz::prelude::*;

const RESULT: usize = 0; // the two matrices, by their place in the array that holds them
const POWER: usize = 1;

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

/// Write matrices[a] × matrices[b] into matrices[product], which may be a or b itself: every entry is worked
/// out before any is written. With a modulus of 0 nothing is reduced, and the entries must stay below 2^31.
fn multiply(matrices: &mut [TracedGrid; 2], a: usize, b: usize, product: usize, modulus: i64) {
    let mut entries = [[0i64; 2]; 2];
    for i in 0..2 {
        for j in 0..2 {
            let mut total = 0;
            for k in 0..2 {
                // row i of a times column j of b
                let left = matrices[a].get(i, k);
                let right = matrices[b].get(k, j);
                total += left * right;
            }
            entries[i][j] = if modulus > 0 { total % modulus } else { total };
        }
    }
    for i in 0..2 {
        for j in 0..2 {
            matrices[product].set(i, j, entries[i][j]);
        }
    }
}

/// Return the nth Fibonacci number, modulo modulus unless it is 0. Without a modulus n must be at most 45.
/// [[1, 1], [1, 0]] to the power n is [[F(n + 1), F(n)], [F(n), F(n - 1)]]: each multiplication by the matrix
/// moves the pair (F(k + 1), F(k)) one step along.
fn fibonacci(n: i64, modulus: i64, t: &Tracer) -> i64 {
    let labels = ["0", "1"];
    let mut result = t.table("result", &labels, &labels);
    for i in 0..2 {
        for j in 0..2 {
            result.set(i, j, if i == j { 1 } else { 0 }); // the identity: the matrix to the power 0
        }
    }
    let mut power = t.table("power", &labels, &labels);
    for i in 0..2 {
        for j in 0..2 {
            power.set(i, j, if i == 1 && j == 1 { 0 } else { 1 }); // the matrix to the power 1, then 2, 4, 8, ...
        }
    }
    let mut matrices = [result, power];
    let digits = binary_digits(n);
    let count = digits.len();
    let places: Vec<String> = (0..count).rev().map(|k| k.to_string()).collect(); // the bit under k is worth 2^k
    let spec = Json::object(vec![
        ("values", Json::from(vec![Json::from(&digits)])),
        ("row_labels", Json::from(vec!["n"])),
        ("col_labels", Json::from(places)),
    ]);
    let bits = t.grid("bits of n", &spec);
    for i in (0..count).rev() {
        // from the least significant bit
        if bits.get(0, i) == 1 {
            multiply(&mut matrices, RESULT, POWER, RESULT, modulus); // this power of two is part of n
            bits.mark(0, i, "path");
        }
        if i > 0 {
            // after the last bit, another square would never be used
            multiply(&mut matrices, POWER, POWER, POWER, modulus);
            t.set("power of the matrix", 1i64 << (count - i));
        }
    }
    let answer = matrices[RESULT].get(0, 1);
    matrices[RESULT].mark(0, 1, "path");
    t.set("F(n)", answer);
    if modulus > 0 {
        t.note(format!("F({n}) leaves {answer} when divided by {modulus}"));
    } else {
        t.note(format!("F({n}) = {answer}"));
    }
    answer
}

pub fn run(input: &Json, t: &Tracer) {
    let modulus = if input.contains("modulus") { input["modulus"].as_i64() } else { 0 };
    fibonacci(input["n"].as_i64(), modulus, t);
}

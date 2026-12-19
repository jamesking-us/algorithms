//! Rod cutting: cut a rod into pieces that sell for the most in total.

use algoviz::prelude::*;

/// price[k] is what a piece of length k sells for; price[0] is 0.
///
/// Return the lengths of the pieces that earn the most from a rod of length price.size() - 1.
fn rod_cutting(price: &TracedArray, t: &Tracer) -> Vec<i64> {
    let n = price.size() - 1;
    let mut dp = t.array("dp", vec![0; n + 1]); // dp[length]: the most a rod of that length can earn
    let mut cut = t.array("cut", vec![0; n + 1]); // cut[length]: the piece to cut off first to earn it

    for length in 1..=n {
        dp.pointer("length", length);
        let mut best = -1;
        let mut best_piece = 0;
        for piece in 1..=length {
            let sold = price.get(piece);
            let rest = dp.get(length - piece);
            if sold + rest > best {
                best = sold + rest;
                best_piece = piece;
            }
        }
        dp.set(length, best);
        cut.set(length, best_piece);
    }
    let revenue = dp.get(n);
    t.set("revenue", revenue);

    // Walk back: cut off the recorded first piece, then do the same with what is left.
    let mut pieces = Vec::new();
    let mut remaining = n as i64;
    while remaining > 0 {
        let piece = cut.get(remaining);
        cut.mark(remaining, "path");
        pieces.push(piece);
        remaining -= piece;
    }
    pieces
}

pub fn run(input: &Json, t: &Tracer) {
    let mut prices = vec![0];
    for p in input["prices"].as_i64_vec() {
        prices.push(p);
    }
    let price = t.array("price", prices);
    rod_cutting(&price, t);
}

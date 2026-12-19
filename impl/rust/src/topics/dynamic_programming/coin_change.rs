//! Coin change: the fewest coins that add up to an amount, built up from smaller amounts.

use algoviz::prelude::*;

/// Return a shortest list of coins that add up to amount, or nothing if no list does.
fn coin_change(coins: &TracedArray, amount: i64, t: &Tracer) -> Option<Vec<i64>> {
    let impossible = amount + 1; // every coin is worth at least 1, so no real answer uses this many
    let mut unknown = vec![impossible; amount as usize + 1];
    unknown[0] = 0;
    let mut dp = t.array("dp", unknown); // dp[a]: the fewest coins that make a
    let mut used = t.array("used", vec![0; amount as usize + 1]); // used[a]: the coin added last to make a

    for a in 1..=amount {
        dp.pointer("amount", a);
        let mut best = impossible;
        let mut best_coin = 0;
        for k in 0..coins.size() {
            let coin = coins.get(k);
            if coin <= a {
                let candidate = dp.get(a - coin) + 1; // make a - coin, then add this coin
                if candidate < best {
                    best = candidate;
                    best_coin = coin;
                }
            }
        }
        if best < impossible {
            dp.set(a, best);
            used.set(a, best_coin);
        } else {
            dp.mark(a, "rejected");
        }
    }

    let fewest = dp.get(amount);
    if fewest == impossible {
        t.note("No combination of these coins makes the amount");
        return None;
    }
    t.set("fewest coins", fewest);

    // Walk back: each step removes the coin that was added last.
    let mut chosen = Vec::new();
    let mut remaining = amount;
    while remaining > 0 {
        let coin = used.get(remaining);
        used.mark(remaining, "path");
        chosen.push(coin);
        remaining -= coin;
    }
    Some(chosen)
}

pub fn run(input: &Json, t: &Tracer) {
    let coins = t.array("coins", input["coins"].as_i64_vec());
    coin_change(&coins, input["amount"].as_i64(), t);
}

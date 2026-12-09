// Coin change: the fewest coins that add up to an amount, built up from smaller amounts.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Optional;

public final class CoinChange {
    private CoinChange() {}

    /** Return a shortest list of coins that add up to amount, or nothing if no list does. */
    public static Optional<List<Integer>> solve(TracedArray coins, int amount, Tracer t) {
        int impossible = amount + 1; // every coin is worth at least 1, so no real answer uses this many
        int[] unknown = new int[amount + 1];
        Arrays.fill(unknown, impossible);
        unknown[0] = 0;
        TracedArray dp = t.array("dp", unknown); // dp[a]: the fewest coins that make a
        TracedArray used = t.array("used", new int[amount + 1]); // used[a]: the coin added last to make a

        for (int a = 1; a <= amount; a++) {
            dp.pointer("amount", a);
            int best = impossible;
            int bestCoin = 0;
            for (int k = 0; k < coins.size(); k++) {
                int coin = coins.get(k);
                if (coin <= a) {
                    int candidate = dp.get(a - coin) + 1; // make a - coin, then add this coin
                    if (candidate < best) {
                        best = candidate;
                        bestCoin = coin;
                    }
                }
            }
            if (best < impossible) {
                dp.set(a, best);
                used.set(a, bestCoin);
            } else {
                dp.mark(a, "rejected");
            }
        }

        int fewest = dp.get(amount);
        if (fewest == impossible) {
            t.note("No combination of these coins makes the amount");
            return Optional.empty();
        }
        t.set("fewest coins", fewest);

        // Walk back: each step removes the coin that was added last.
        List<Integer> chosen = new ArrayList<>();
        int remaining = amount;
        while (remaining > 0) {
            int coin = used.get(remaining);
            used.mark(remaining, "path");
            chosen.add(coin);
            remaining -= coin;
        }
        return Optional.of(chosen);
    }

    public static void run(Json input, Tracer t) {
        solve(t.array("coins", input.get("coins")), input.get("amount").asInt(), t);
    }
}

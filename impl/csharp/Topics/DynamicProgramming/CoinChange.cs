// Coin change: the fewest coins that add up to an amount, built up from smaller amounts.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class CoinChange
{
    /// <summary>Return a shortest list of coins that add up to amount, or null if no list does.</summary>
    public static List<int>? Solve(TracedArray coins, int amount, Tracer t)
    {
        int impossible = amount + 1; // every coin is worth at least 1, so no real answer uses this many
        int[] unknown = Enumerable.Repeat(impossible, amount + 1).ToArray();
        unknown[0] = 0;
        TracedArray dp = t.Array("dp", unknown); // dp[a]: the fewest coins that make a
        TracedArray used = t.Array("used", new int[amount + 1]); // used[a]: the coin added last to make a

        for (int a = 1; a <= amount; a++)
        {
            dp.Pointer("amount", a);
            int best = impossible;
            int bestCoin = 0;
            for (int k = 0; k < coins.Length; k++)
            {
                int coin = coins.Get(k);
                if (coin <= a)
                {
                    int candidate = dp.Get(a - coin) + 1; // make a - coin, then add this coin
                    if (candidate < best)
                    {
                        best = candidate;
                        bestCoin = coin;
                    }
                }
            }
            if (best < impossible)
            {
                dp.Set(a, best);
                used.Set(a, bestCoin);
            }
            else
            {
                dp.Mark(a, "rejected");
            }
        }

        int fewest = dp.Get(amount);
        if (fewest == impossible)
        {
            t.Note("No combination of these coins makes the amount");
            return null;
        }
        t.Set("fewest coins", fewest);

        // Walk back: each step removes the coin that was added last.
        var chosen = new List<int>();
        int remaining = amount;
        while (remaining > 0)
        {
            int coin = used.Get(remaining);
            used.Mark(remaining, "path");
            chosen.Add(coin);
            remaining -= coin;
        }
        return chosen;
    }

    public static void Run(JsonElement input, Tracer t) =>
        Solve(t.Array("coins", input.GetProperty("coins")), input.GetProperty("amount").GetInt32(), t);
}

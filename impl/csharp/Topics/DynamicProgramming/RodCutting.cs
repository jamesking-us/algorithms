// Rod cutting: cut a rod into pieces that sell for the most in total.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class RodCutting
{
    /// <summary>
    /// price[k] is what a piece of length k sells for; price[0] is 0.
    /// Return the lengths of the pieces that earn the most from a rod of length price.Length - 1.
    /// </summary>
    public static List<int> Solve(TracedArray price, Tracer t)
    {
        int n = price.Length - 1;
        TracedArray dp = t.Array("dp", new int[n + 1]); // dp[length]: the most a rod of that length can earn
        TracedArray cut = t.Array("cut", new int[n + 1]); // cut[length]: the piece to cut off first to earn it

        for (int length = 1; length <= n; length++)
        {
            dp.Pointer("length", length);
            int best = -1;
            int bestPiece = 0;
            for (int piece = 1; piece <= length; piece++)
            {
                int sold = price.Get(piece);
                int rest = dp.Get(length - piece);
                if (sold + rest > best)
                {
                    best = sold + rest;
                    bestPiece = piece;
                }
            }
            dp.Set(length, best);
            cut.Set(length, bestPiece);
        }
        int revenue = dp.Get(n);
        t.Set("revenue", revenue);

        // Walk back: cut off the recorded first piece, then do the same with what is left.
        var pieces = new List<int>();
        int remaining = n;
        while (remaining > 0)
        {
            int piece = cut.Get(remaining);
            cut.Mark(remaining, "path");
            pieces.Add(piece);
            remaining -= piece;
        }
        return pieces;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        IEnumerable<int> prices = input.GetProperty("prices").EnumerateArray().Select(v => v.GetInt32());
        Solve(t.Array("price", prices.Prepend(0)), t);
    }
}

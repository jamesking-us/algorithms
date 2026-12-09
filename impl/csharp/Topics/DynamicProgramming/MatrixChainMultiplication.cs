// Matrix-chain multiplication: the order of multiplying a chain of matrices that costs least.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class MatrixChainMultiplication
{
    /// <summary>
    /// Matrix k (counting from 0) has dims[k] rows and dims[k + 1] columns.
    /// Return the fewest scalar multiplications that multiply the whole chain, and an order
    /// that achieves it, written with brackets.
    /// </summary>
    public static (int Cost, string Order) Solve(int[] dims, Tracer t)
    {
        int n = dims.Length - 1;
        var names = new List<string>();
        var rowLabels = new List<string>();
        for (int k = 0; k < n; k++)
        {
            names.Add(((char)('A' + k)).ToString()); // the matrices are called A, B, C, ...
            rowLabels.Add($"{names[k]} {dims[k]}x{dims[k + 1]}");
        }
        TracedGrid dp = t.Table("dp", rowLabels, names); // dp[i][j]: the cheapest way to multiply matrices i..j
        int[,] split = new int[n, n]; // where that cheapest way makes its last multiplication
        for (int i = 0; i < n; i++)
        {
            dp.Set(i, i, 0); // a single matrix needs no multiplication
        }

        for (int length = 2; length <= n; length++)
        {
            t.Set("chain length", length);
            for (int i = 0; i + length <= n; i++)
            {
                int j = i + length - 1;
                int best = -1;
                for (int k = i; k < j; k++)
                {
                    int left = dp.Get(i, k);
                    int right = dp.Get(k + 1, j);
                    int cost = left + right + dims[i] * dims[k + 1] * dims[j + 1];
                    if (best == -1 || cost < best)
                    {
                        best = cost;
                        split[i, j] = k;
                    }
                }
                dp.Set(i, j, best);
            }
        }
        int cheapest = dp.Value(0, n - 1);
        t.Set("cost", cheapest);
        string order = Parenthesize(dp, split, names, 0, n - 1);
        t.Set("order", order);
        return (cheapest, order);
    }

    /// <summary>Mark the subchains that the best order multiplies, and write that order with brackets.</summary>
    private static string Parenthesize(TracedGrid dp, int[,] split, List<string> names, int i, int j)
    {
        if (i == j)
        {
            return names[i];
        }
        dp.Mark(i, j, "path");
        int k = split[i, j];
        string left = Parenthesize(dp, split, names, i, k);
        string right = Parenthesize(dp, split, names, k + 1, j);
        return "(" + left + " " + right + ")";
    }

    public static void Run(JsonElement input, Tracer t) =>
        Solve(input.GetProperty("dims").EnumerateArray().Select(v => v.GetInt32()).ToArray(), t);
}

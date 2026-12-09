// Dynamic time warping: how alike two series are when either may run faster or slower in places.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class DynamicTimeWarping
{
    /// <summary>
    /// Match every sample of a with one or more samples of b, and the other way round, keeping both
    /// in order, so that the total of |a[i] - b[j]| over the matched pairs is as small as possible.
    /// Return the matched pairs (i, j) from first to last. Both series have at least one sample.
    /// </summary>
    public static List<(int I, int J)> Warp(int[] a, int[] b, Tracer t)
    {
        int n = a.Length, m = b.Length;
        // Draw a above b: x is the time, y the value, and a is lifted clear of b.
        int high = Math.Max(a.Max(), b.Max());
        int lift = high + 2;
        TracedPlane series = t.Plane("series", JsonSerializer.SerializeToElement(new
        {
            x_min = 0, x_max = Math.Max(Math.Max(n, m), 2) - 1, y_min = 0, y_max = lift + high + 1, x_label = "time",
        }));
        for (int r = 0; r < n; r++)
        {
            series.Add(r, a[r] + lift, r == 0 ? "a" : null);
        }
        series.Path("a", Enumerable.Range(0, n).Select(r => ((double)r, (double)(a[r] + lift))));
        for (int c = 0; c < m; c++)
        {
            series.Add(c, b[c], c == 0 ? "b" : null);
        }
        series.Path("b", Enumerable.Range(0, m).Select(c => ((double)c, (double)b[c])));

        // cost[i][j]: the cheapest warping of a[0..i] against b[0..j].
        TracedGrid cost = t.Table("cost", a.Select(v => v.ToString()).ToList(), b.Select(v => v.ToString()).ToList());
        for (int r = 0; r < n; r++)
        {
            for (int c = 0; c < m; c++)
            {
                int apart = Math.Abs(a[r] - b[c]);
                if (r == 0 && c == 0)
                {
                    cost.Set(r, c, apart);
                }
                else if (r == 0)
                {
                    int left = cost.Get(r, c - 1); // b runs on while a waits at its first sample
                    cost.Set(r, c, apart + left);
                }
                else if (c == 0)
                {
                    int above = cost.Get(r - 1, c);
                    cost.Set(r, c, apart + above);
                }
                else
                {
                    int diagonal = cost.Get(r - 1, c - 1); // both move on
                    int above = cost.Get(r - 1, c); // a moves on, b waits
                    int left = cost.Get(r, c - 1); // b moves on, a waits
                    cost.Set(r, c, apart + Math.Min(diagonal, Math.Min(above, left)));
                }
            }
        }
        t.Set("distance", cost.Value(n - 1, m - 1));

        // Walk back from the corner along the cheapest steps, and join each matched pair in the picture.
        var pairs = new List<(int I, int J)>();
        int i = n - 1, j = m - 1;
        while (true)
        {
            cost.Mark(i, j, "path");
            series.Path($"a{i}-b{j}", [(i, a[i] + lift), (j, b[j])], state: "path");
            pairs.Add((i, j));
            if (i == 0 && j == 0)
            {
                break;
            }
            if (i == 0)
            {
                j--;
            }
            else if (j == 0)
            {
                i--;
            }
            else
            {
                int diagonal = cost.Value(i - 1, j - 1);
                int above = cost.Value(i - 1, j);
                int left = cost.Value(i, j - 1);
                if (diagonal <= above && diagonal <= left)
                {
                    i--;
                    j--;
                }
                else if (above <= left)
                {
                    i--;
                }
                else
                {
                    j--;
                }
            }
        }
        pairs.Reverse();
        return pairs;
    }

    public static void Run(JsonElement input, Tracer t) =>
        Warp(Integers(input.GetProperty("a")), Integers(input.GetProperty("b")), t);

    private static int[] Integers(JsonElement list) => list.EnumerateArray().Select(v => v.GetInt32()).ToArray();
}

// Longest bitonic subsequence: the longest run that rises and then falls, from two passes of LIS.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class LongestBitonicSubsequence
{
    /// <summary>Return the indices of a longest subsequence of a that strictly increases and then strictly decreases.</summary>
    public static List<int> Solve(TracedArray a, Tracer t)
    {
        int n = a.Length;
        TracedArray rising = t.Array("rising", new int[n]); // rising[i]: the longest increasing run that ends at a[i]
        TracedArray falling = t.Array("falling", new int[n]); // falling[i]: the longest decreasing run that starts at a[i]
        int[] before = Enumerable.Repeat(-1, n).ToArray(); // the element before a[i] in its rising run, or -1
        int[] after = Enumerable.Repeat(-1, n).ToArray(); // the element after a[i] in its falling run, or -1

        // From the left: the longest increasing subsequence ending at each element.
        for (int i = 0; i < n; i++)
        {
            a.Pointer("i", i);
            int best = 1;
            for (int j = 0; j < i; j++)
            {
                if (a.Less(j, i))
                {
                    int candidate = rising.Get(j) + 1;
                    if (candidate > best)
                    {
                        best = candidate;
                        before[i] = j;
                    }
                }
            }
            rising.Set(i, best);
        }

        // From the right: the longest decreasing subsequence starting at each element.
        for (int i = n - 1; i >= 0; i--)
        {
            a.Pointer("i", i);
            int best = 1;
            for (int j = i + 1; j < n; j++)
            {
                if (a.Less(j, i))
                {
                    int candidate = falling.Get(j) + 1;
                    if (candidate > best)
                    {
                        best = candidate;
                        after[i] = j;
                    }
                }
            }
            falling.Set(i, best);
        }
        a.Pointer("i", -1);

        // Join them at every possible peak; the peak is counted in both, so subtract one.
        TracedArray total = t.Array("bitonic", new int[n]);
        int peak = 0;
        for (int i = 0; i < n; i++)
        {
            int up = rising.Get(i);
            int down = falling.Get(i);
            total.Set(i, up + down - 1);
            if (total.Peek(i) > total.Peek(peak))
            {
                peak = i;
            }
        }
        total.Mark(peak, "done");
        a.Mark(peak, "pivot");
        t.Set("longest", total.Peek(peak));

        // Walk back down the rising side and forward down the falling side.
        var indices = new List<int>();
        int k = before[peak];
        while (k != -1)
        {
            a.Mark(k, "path");
            indices.Add(k);
            k = before[k];
        }
        indices.Reverse();
        indices.Add(peak);
        k = after[peak];
        while (k != -1)
        {
            a.Mark(k, "path");
            indices.Add(k);
            k = after[k];
        }
        return indices;
    }

    public static void Run(JsonElement input, Tracer t) => Solve(t.Array("a", input.GetProperty("values")), t);
}

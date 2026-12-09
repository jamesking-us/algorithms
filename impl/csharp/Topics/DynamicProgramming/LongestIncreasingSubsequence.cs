// Longest increasing subsequence, the quadratic way: extend the best run that ends earlier.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class LongestIncreasingSubsequence
{
    /// <summary>Return the indices of a longest strictly increasing subsequence of a.</summary>
    public static List<int> Solve(TracedArray a, Tracer t)
    {
        int n = a.Length;
        TracedArray length = t.Array("length", new int[n]); // length[i]: the longest increasing run that ends at a[i]
        int[] previous = Enumerable.Repeat(-1, n).ToArray(); // the element before a[i] in that run, or -1 if a[i] starts it
        int longest = 0;
        int last = -1;

        for (int i = 0; i < n; i++)
        {
            a.Pointer("i", i);
            int best = 1; // a[i] on its own
            for (int j = 0; j < i; j++)
            {
                if (a.Less(j, i))
                {
                    int candidate = length.Get(j) + 1; // put a[i] after the best run ending at a[j]
                    if (candidate > best)
                    {
                        best = candidate;
                        previous[i] = j;
                    }
                }
            }
            length.Set(i, best);
            if (best > longest)
            {
                longest = best;
                last = i;
            }
        }
        t.Set("longest", longest);

        // Walk back through the links from the end of the longest run.
        var indices = new List<int>();
        int k = last;
        while (k != -1)
        {
            a.Mark(k, "path");
            indices.Add(k);
            k = previous[k];
        }
        indices.Reverse();
        return indices;
    }

    public static void Run(JsonElement input, Tracer t) => Solve(t.Array("a", input.GetProperty("values")), t);
}

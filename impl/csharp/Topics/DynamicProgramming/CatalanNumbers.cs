// Catalan numbers: count the ways to write n matching pairs of brackets, from the counts for fewer pairs.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class CatalanNumbers
{
    /// <summary>
    /// Every sequence of matching brackets with this many pairs, written as "(" inside ")" after.
    /// They come grouped by how many pairs the first bracket encloses, as in the recurrence.
    /// </summary>
    public static List<string> BracketSequences(int pairs)
    {
        if (pairs == 0)
        {
            return [""];
        }
        var found = new List<string>();
        for (int inside = 0; inside < pairs; inside++)
        {
            foreach (string a in BracketSequences(inside))
            {
                foreach (string b in BracketSequences(pairs - 1 - inside))
                {
                    found.Add("(" + a + ")" + b);
                }
            }
        }
        return found;
    }

    /// <summary>Return C(n), the number of sequences of n matching bracket pairs, and list the sequences of `listed` pairs.</summary>
    public static int Solve(int n, int listed, Tracer t)
    {
        var sizes = Enumerable.Range(0, n + 1).Select(m => m.ToString()).ToList();
        TracedGrid numbers = t.Table("catalan", ["C"], sizes); // catalan[m]: C(m)
        var pairLabels = Enumerable.Range(1, n).Select(m => m == 1 ? "1 pair" : $"{m} pairs").ToList();
        TracedGrid terms = t.Table("terms", pairLabels, sizes.Take(n).ToList());
        // terms[m - 1][i]: the sequences of m pairs whose first bracket encloses i pairs, C(i) * C(m - 1 - i)
        numbers.Set(0, 0, 1); // one sequence with no brackets: the empty one

        for (int m = 1; m <= n; m++)
        {
            int total = 0;
            for (int i = 0; i < m; i++)
            {
                int inside = numbers.Get(0, i); // what the first bracket encloses
                int after = numbers.Get(0, m - 1 - i); // what follows it
                terms.Set(m - 1, i, inside * after);
                total += inside * after;
            }
            numbers.Set(0, m, total);
        }
        t.Set($"C({n})", numbers.Value(0, n));

        // Write out the sequences of `listed` pairs, one group of the recurrence at a time.
        for (int pairsInside = 0; pairsInside < listed; pairsInside++)
        {
            int pairsAfter = listed - 1 - pairsInside;
            TracedText group = t.Text($"({pairsInside}){pairsAfter}", ""); // named after its shape: ( inside ) after
            terms.Mark(listed - 1, pairsInside, "active");
            foreach (string a in BracketSequences(pairsInside))
            {
                foreach (string b in BracketSequences(pairsAfter))
                {
                    string separator = group.Length == 0 ? "" : " ";
                    group.Append(separator + "(" + a + ")" + b);
                }
            }
            terms.Mark(listed - 1, pairsInside, "done");
        }
        return numbers.Value(0, n);
    }

    public static void Run(JsonElement input, Tracer t) =>
        Solve(input.GetProperty("n").GetInt32(), input.GetProperty("list").GetInt32(), t);
}

// Property-based testing and shrinking: instead of hand-picked examples, state a property that must
// hold for every input, generate random inputs until one breaks it, then shrink that input: try smaller
// variants (drop an element, halve a number) and keep any that still fails, until no variant does. What is
// left is a small counterexample that shows the bug with nothing else in the way.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class PropertyBasedShrinking
{
    /// <summary>Meant to return the largest element. The loop stops one short, so it never looks at the
    /// last.</summary>
    public static int LargestSkippingLast(IReadOnlyList<int> xs)
    {
        int best = xs[0];
        for (int i = 1; i < xs.Count - 1; i++)
        {
            if (xs[i] > best)
            {
                best = xs[i];
            }
        }
        return best;
    }

    /// <summary>Meant to return the sum. It copies the list into a buffer with room for three numbers
    /// first, so anything after the third is left out.</summary>
    public static int SumOfFirstThree(IReadOnlyList<int> xs)
    {
        int[] buffer = xs.Take(3).ToArray();
        int total = 0;
        foreach (int x in buffer)
        {
            total += x;
        }
        return total;
    }

    /// <summary>Meant to sort. It builds the answer by inserting each new value in place, and skips a
    /// value it has already placed, so repeated values are lost.</summary>
    public static List<int> SortDroppingRepeats(IReadOnlyList<int> xs)
    {
        var sorted = new List<int>();
        foreach (int x in xs)
        {
            int at = 0;
            while (at < sorted.Count && sorted[at] < x)
            {
                at++;
            }
            if (at == sorted.Count || sorted[at] != x)
            {
                sorted.Insert(at, x);
            }
        }
        return sorted;
    }

    /// <summary>The property of each function under test. True if it holds for this input.</summary>
    public static bool Holds(string function, IReadOnlyList<int> xs)
    {
        if (function == "largest")
        {
            int result = LargestSkippingLast(xs);
            return xs.All(x => result >= x); // the largest is at least every element
        }
        if (function == "sum")
        {
            return SumOfFirstThree(xs) == SumOfFirstThree(xs.Reverse().ToList()); // a sum does not depend on the order
        }
        return SortDroppingRepeats(xs).Count == xs.Count; // sorting keeps every element
    }

    /// <summary>A list as it is written: [3, 0, 7].</summary>
    private static string Show(IReadOnlyList<int> xs) => "[" + string.Join(", ", xs) + "]";

    public sealed class Search(string function, int width, Tracer t)
    {
        private readonly TracedGrid _table = t.Table("candidates", [],
            Enumerable.Range(0, width).Select(c => c.ToString()).Append("holds?").ToList());
        private readonly int _verdict = width; // the column that says whether the property held
        private int _lastFailing = -1; // the row of the latest candidate that failed

        public int Tried { get; private set; }

        /// <summary>Mark the latest candidate that failed: nothing smaller was found.</summary>
        public void MarkSmallest() => _table.Mark(_lastFailing, _verdict, "done");

        /// <summary>Run the property on a candidate and add it to the table. Return true if the property
        /// FAILS.</summary>
        public bool Fails(string label, IReadOnlyList<int> xs)
        {
            Tried++;
            int row = _table.AddRow(label);
            for (int c = 0; c < xs.Count; c++)
            {
                _table.Set(row, c, xs[c]);
            }
            bool ok = Holds(function, xs);
            _table.SetText(row, _verdict, ok ? "yes" : "no");
            _table.Mark(row, _verdict, ok ? "visited" : "target");
            if (!ok)
            {
                _lastFailing = row;
            }
            return !ok;
        }

        /// <summary>Try random lists until one breaks the property. Return it, or null if
        /// <paramref name="tests"/> lists all pass.</summary>
        public List<int>? Generate(int tests, int maxLength, int maxValue, Prng prng)
        {
            for (int test = 1; test <= tests; test++)
            {
                int length = 1 + prng.NextInt(maxLength);
                var xs = new List<int>();
                for (int k = 0; k < length; k++)
                {
                    xs.Add(prng.NextInt(maxValue + 1));
                }
                if (Fails($"test {test}", xs))
                {
                    return xs;
                }
            }
            return null;
        }

        /// <summary>Make a failing input smaller, one accepted step at a time, until no step keeps it
        /// failing.</summary>
        public List<int> Shrink(List<int> xs)
        {
            int step = 0;
            bool improved = true;
            while (improved)
            {
                improved = false;
                int i = 0;
                while (i < xs.Count && xs.Count > 1) // first try leaving each element out
                {
                    step++;
                    var candidate = new List<int>(xs);
                    candidate.RemoveAt(i);
                    if (Fails($"drop {step}", candidate))
                    {
                        xs = candidate;
                        improved = true;
                        t.Set("smallest failing", Show(xs));
                    }
                    else
                    {
                        i++;
                    }
                }
                for (i = 0; i < xs.Count; i++) // then try halving each number, for as long as that keeps failing
                {
                    while (xs[i] > 0)
                    {
                        step++;
                        var candidate = new List<int>(xs) { [i] = xs[i] / 2 };
                        if (!Fails($"halve {step}", candidate))
                        {
                            break;
                        }
                        xs = candidate;
                        improved = true;
                        t.Set("smallest failing", Show(xs));
                    }
                }
            }
            return xs;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "Fails: kept");
        t.Legend("visited", "Holds: discarded");
        t.Legend("done", "Smallest found");
        int maxLength = input.GetProperty("max_length").GetInt32();
        int tests = input.GetProperty("tests").GetInt32();
        var search = new Search(input.GetProperty("function").GetString()!, maxLength, t);
        List<int>? failing = search.Generate(tests, maxLength, input.GetProperty("max_value").GetInt32(),
            new Prng(input.GetProperty("seed").GetUInt64()));
        if (failing is null)
        {
            t.Note($"All {tests} random lists satisfy the property. That is no proof: "
                + "the generator may never produce the input that breaks it");
            return;
        }
        t.Set("smallest failing", Show(failing));
        t.Note($"Test {search.Tried} breaks the property with {Show(failing)}. Now shrink it: "
            + "keep any smaller list that still fails");
        List<int> smallest = search.Shrink(failing);
        search.MarkSmallest();
        t.Note($"No smaller variant of {Show(smallest)} fails: it is the counterexample to report, "
            + $"after {search.Tried} lists tried");
    }
}

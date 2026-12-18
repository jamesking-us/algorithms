// Delta debugging (the ddmin algorithm): a long input makes a program fail, and most of it has nothing
// to do with the failure. Cut the input into chunks and test each chunk alone, then the input without each
// chunk; keep any smaller input that still fails and start again from it. When nothing can be dropped, cut
// finer, until no single element can be removed. The program is a stand-in: it fails when its input holds
// certain elements in a certain order.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class DeltaDebugging
{
    /// <summary>Stand-in for running the program: it fails when the elements of `trigger` all occur in
    /// the input, in that order, with anything in between.</summary>
    public static bool Fails(IReadOnlyList<string> candidate, IReadOnlyList<string> trigger)
    {
        int matched = 0;
        foreach (string element in candidate)
        {
            if (matched < trigger.Count && element == trigger[matched])
            {
                matched++;
            }
        }
        return matched == trigger.Count;
    }

    public sealed class Reducer(IReadOnlyList<string> elements, IReadOnlyList<string> trigger, Tracer t)
    {
        public TracedGrid Table { get; } =
            t.Table("tests", [], [.. Enumerable.Range(1, elements.Count).Select(i => i.ToString()), "fails?"]);
        public int Verdict { get; } = elements.Count; // the column that says whether the program failed
        public int Tests { get; private set; }
        public int Smallest { get; private set; } = -1; // the row of the smallest failing input so far
        private readonly List<List<int>> _passed = []; // the inputs already seen to pass, which need no second run

        /// <summary>Run the program on the elements numbered in `kept`, a part of the `current` input, and
        /// add the test to the table. Return true if the program still fails. An input that has passed
        /// before is not run again.</summary>
        public bool Test(string label, List<int> kept, List<int> current)
        {
            if (_passed.Any(earlier => earlier.SequenceEqual(kept)))
            {
                return false;
            }
            int row = Table.AddRow(label);
            int at = 0;
            foreach (int i in current)
            {
                if (at < kept.Count && kept[at] == i)
                {
                    Table.SetText(row, i, elements[i]);
                    at++;
                }
                else
                {
                    Table.Mark(row, i, "rejected");
                }
            }
            bool failed = Fails(kept.Select(i => elements[i]).ToList(), trigger);
            Tests++;
            t.Set("tests run", Tests);
            Table.SetText(row, Verdict, failed ? "yes" : "no");
            Table.Mark(row, Verdict, failed ? "target" : "visited");
            if (failed)
            {
                Smallest = row;
                t.Set("smallest failing", kept.Count);
            }
            else
            {
                _passed.Add(kept);
            }
            return failed;
        }

        /// <summary>Reduce the input to elements that are all needed. Return their numbers; removing any
        /// one of them makes the failure go away.</summary>
        public List<int> Ddmin()
        {
            List<int> current = Enumerable.Range(0, elements.Count).ToList();
            int pieces = 2; // how many chunks the input is cut into
            while (current.Count >= 2)
            {
                int size = current.Count;
                var chunks = new List<List<int>>();
                for (int k = 0; k < pieces; k++)
                {
                    chunks.Add(current[(k * size / pieces)..((k + 1) * size / pieces)]);
                }
                bool reduced = false;
                for (int k = 0; k < pieces; k++) // does one chunk fail alone?
                {
                    if (Test($"only {k + 1} of {pieces}", chunks[k], current))
                    {
                        current = chunks[k];
                        pieces = 2;
                        reduced = true;
                        break;
                    }
                }
                if (!reduced && pieces > 2) // does the input fail without one chunk? (With two chunks that is the other chunk.)
                {
                    for (int k = 0; k < pieces; k++)
                    {
                        List<int> rest = current.Where(i => !chunks[k].Contains(i)).ToList();
                        if (Test($"drop {k + 1} of {pieces}", rest, current))
                        {
                            current = rest;
                            pieces--;
                            reduced = true;
                            break;
                        }
                    }
                }
                if (!reduced)
                {
                    if (pieces >= current.Count)
                    {
                        break; // every chunk is one element, and none can go
                    }
                    pieces = Math.Min(2 * pieces, current.Count);
                }
            }
            return current;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("rejected", "Left out of this test");
        t.Legend("target", "Still fails: keep this input");
        t.Legend("visited", "Passes: put it back");
        t.Legend("done", "Smallest failing input");
        List<string> elements = input.GetProperty("elements").EnumerateArray().Select(e => e.GetString()!).ToList();
        List<string> trigger = input.GetProperty("trigger").EnumerateArray().Select(e => e.GetString()!).ToList();
        var reducer = new Reducer(elements, trigger, t);
        List<int> everything = Enumerable.Range(0, elements.Count).ToList();
        if (!reducer.Test("input", everything, everything))
        {
            t.Note("The program passes on this input: there is no failure to reduce");
            return;
        }
        List<int> smallest = reducer.Ddmin();
        foreach (int i in smallest)
        {
            reducer.Table.Mark(reducer.Smallest, i, "done");
        }
        reducer.Table.Mark(reducer.Smallest, reducer.Verdict, "done");
        t.Note($"Reduced from {elements.Count} elements to {smallest.Count}: the program passes if any one more is "
            + $"removed. That took {reducer.Tests} tests");
    }
}

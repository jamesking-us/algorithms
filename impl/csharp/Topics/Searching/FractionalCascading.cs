// Fractional cascading: search several sorted lists for the same value with one binary search, then a
// constant amount of work per list, by copying every second value of each list into the list above.
using System.Text.Json;
using Algoviz;

namespace Topics.Searching;

public static class FractionalCascading
{
    /// <summary>
    /// One augmented list: the native values of its own list merged with every second value of the level below.
    /// Values[p] is the value at position p; Native[p] says whether it came from this level's own list.
    /// FirstNative[p] is the index, in the level's own list, of the first native value at or after position p.
    /// Bridge[p] is the position in the level below of the first promoted copy at or after p (or the end).
    /// Both have one more entry than Values, for a search that runs off the end.
    /// </summary>
    public sealed class Level
    {
        public List<int> Values { get; } = [];
        public List<bool> Native { get; } = [];
        public List<int> Source { get; } = []; // where a promoted copy came from in the level below; -1 for natives
        public List<int> FirstNative { get; } = [];
        public List<int> Bridge { get; } = [];
        public int Natives { get; }

        public Level(IReadOnlyList<int> own, Level? below)
        {
            var promoted = new List<int>();
            if (below != null)
            {
                for (int s = 1; s < below.Values.Count; s += 2)
                {
                    promoted.Add(s);
                }
            }
            int i = 0;
            int j = 0;
            while (i < own.Count || j < promoted.Count)
            {
                if (j == promoted.Count || (i < own.Count && own[i] <= below!.Values[promoted[j]]))
                {
                    Values.Add(own[i]);
                    Native.Add(true);
                    Source.Add(-1);
                    i++;
                }
                else
                {
                    Values.Add(below!.Values[promoted[j]]);
                    Native.Add(false);
                    Source.Add(promoted[j]);
                    j++;
                }
            }
            int belowSize = below == null ? 0 : below.Values.Count;
            int natives = 0;
            int copies = 0;
            for (int p = 0; p <= Values.Count; p++)
            {
                FirstNative.Add(natives);
                Bridge.Add(Math.Min(2 * copies + 1, belowSize));
                if (p < Values.Count)
                {
                    if (Native[p])
                    {
                        natives++;
                    }
                    else
                    {
                        copies++;
                    }
                }
            }
            Natives = natives;
        }

        public int Size => Values.Count;
    }

    /// <summary>
    /// The augmented lists, from the bottom up: the last list as it is, each one above merged with every
    /// second value of the one below.
    /// </summary>
    public static List<Level> Build(IReadOnlyList<IReadOnlyList<int>> lists)
    {
        var levels = new List<Level>();
        Level? below = null;
        for (int k = lists.Count - 1; k >= 0; k--)
        {
            below = new Level(lists[k], below);
            levels.Add(below);
        }
        levels.Reverse();
        return levels;
    }

    /// <summary>For each list, the index of its first value &gt;= x (its length if there is none).</summary>
    private static List<int> SearchAll(List<Level> levels, TracedGraph g, List<int> first, TracedGrid answers, Tracer t,
        int query, int x)
    {
        t.Set("x", x);
        var found = new List<int>();
        var nodes = new List<(int Level, int Position)>(); // every node whose mark changed, to put back afterwards
        var bridges = new List<(int Level, int Position)>(); // every bridge followed
        // One binary search, in the top augmented list only.
        Level top = levels[0];
        int lo = 0;
        int hi = top.Size;
        while (lo < hi)
        {
            int mid = lo + (hi - lo) / 2;
            g.MarkNode(first[0] + mid, "active");
            if (top.Values[mid] < x)
            {
                lo = mid + 1;
            }
            else
            {
                hi = mid;
            }
            g.MarkNode(first[0] + mid, Base(top, mid));
        }
        int p = lo;
        for (int k = 0; k < levels.Count; k++)
        {
            Level level = levels[k];
            if (k > 0)
            {
                // Follow the bridge down: the first value >= x in this level is at d or just before it.
                Level above = levels[k - 1];
                int d = above.Bridge[p];
                if (d < level.Size)
                {
                    int copy = BridgeFrom(above, p);
                    g.MarkEdge(first[k - 1] + copy, first[k] + d, "path");
                    bridges.Add((k - 1, copy));
                }
                p = d;
                if (d > 0)
                {
                    g.MarkNode(first[k] + d - 1, "active");
                    if (level.Values[d - 1] >= x)
                    {
                        p = d - 1; // its mark changes again just below
                    }
                    else
                    {
                        g.MarkNode(first[k] + d - 1, Base(level, d - 1));
                    }
                }
            }
            int answer = level.FirstNative[p];
            found.Add(answer);
            int at = NativePosition(level, answer);
            if (p < level.Size && p != at)
            {
                g.MarkNode(first[k] + p, "pivot");
                nodes.Add((k, p));
            }
            if (answer < level.Natives)
            {
                g.MarkNode(first[k] + at, "path");
                nodes.Add((k, at));
                answers.Set(k, query, level.Values[at]);
            }
            else
            {
                answers.SetText(k, query, "none");
            }
        }
        // Put the picture back for the next query.
        foreach (var (k, q) in bridges)
        {
            g.MarkEdge(first[k] + q, first[k + 1] + levels[k].Source[q], "tree");
        }
        foreach (var (k, q) in nodes)
        {
            g.MarkNode(first[k] + q, Base(levels[k], q));
        }
        return found;
    }

    /// <summary>The mark a node has between queries: promoted copies stand out, native values do not.</summary>
    private static string Base(Level level, int p) => level.Native[p] ? "idle" : "frontier";

    /// <summary>The position of the first promoted copy at or after p.</summary>
    private static int BridgeFrom(Level level, int p)
    {
        while (level.Native[p])
        {
            p++;
        }
        return p;
    }

    /// <summary>The position in the augmented list of the native value with this index in the level's own list.</summary>
    private static int NativePosition(Level level, int index)
    {
        for (int p = 0; p < level.Size; p++)
        {
            if (level.Native[p])
            {
                if (index == 0)
                {
                    return p;
                }
                index--;
            }
        }
        return level.Size;
    }

    /// <summary>
    /// Each augmented list as a row of nodes, top to bottom, joined left to right; each promoted copy joined
    /// by a bridge to the value it copies in the row below.
    /// </summary>
    private static JsonElement GraphSpec(List<Level> levels)
    {
        int widest = levels.Max(level => level.Size);
        var nodes = new List<object>();
        var edges = new List<int[]>();
        int first = 0;
        for (int k = 0; k < levels.Count; k++)
        {
            int size = levels[k].Size;
            for (int p = 0; p < size; p++)
            {
                double x = (p + 0.5 + (widest - size) / 2.0) / widest;
                double y = 0.1 + 0.8 * k / Math.Max(1, levels.Count - 1);
                nodes.Add(new { label = levels[k].Values[p].ToString(), x, y });
                if (p > 0)
                {
                    edges.Add([first + p - 1, first + p, 1]);
                }
            }
            if (k > 0)
            {
                int aboveFirst = first - levels[k - 1].Size;
                for (int q = 0; q < levels[k - 1].Size; q++)
                {
                    int source = levels[k - 1].Source[q];
                    if (source >= 0)
                    {
                        edges.Add([aboveFirst + q, first + source, 1]);
                    }
                }
            }
            first += size;
        }
        return JsonSerializer.SerializeToElement(new { directed = false, nodes, edges });
    }

    /// <summary>For each query x, the index in each list of its first value &gt;= x.</summary>
    public static List<List<int>> Search(IReadOnlyList<IReadOnlyList<int>> lists, IReadOnlyList<int> queries, Tracer t)
    {
        List<Level> levels = Build(lists);
        t.Legend("frontier", "Promoted copy");
        t.Legend("tree", "Bridge");
        t.Legend("pivot", "First value >= x");
        t.Legend("path", "Answer");
        TracedGraph g = t.Graph("lists", GraphSpec(levels));
        var first = new List<int>();
        int total = 0;
        foreach (Level level in levels)
        {
            first.Add(total);
            total += level.Size;
        }
        TracedGrid answers = t.Table("answers",
            Enumerable.Range(1, lists.Count).Select(k => $"list {k}").ToList(),
            queries.Select(x => $"x = {x}").ToList());
        // Show how the structure was built, bottom up.
        t.Note($"Row {levels.Count} is list {levels.Count} as it is; each row above adds copies of every second value below it");
        for (int k = levels.Count - 2; k >= 0; k--)
        {
            t.Note($"Row {k + 1}: list {k + 1} merged with every second value of row {k + 2}");
            for (int q = 0; q < levels[k].Size; q++)
            {
                int source = levels[k].Source[q];
                if (source >= 0)
                {
                    g.MarkNode(first[k] + q, "frontier");
                    g.MarkEdge(first[k] + q, first[k + 1] + source, "tree");
                }
            }
        }
        var results = new List<List<int>>();
        for (int query = 0; query < queries.Count; query++)
        {
            int x = queries[query];
            t.Note($"Find the first value >= {x} in every list: binary search the top row, then follow bridges down");
            results.Add(SearchAll(levels, g, first, answers, t, query, x));
        }
        return results;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var lists = input.GetProperty("lists").EnumerateArray()
            .Select(list => (IReadOnlyList<int>)list.EnumerateArray().Select(v => v.GetInt32()).ToList())
            .ToList();
        var queries = input.GetProperty("queries").EnumerateArray().Select(v => v.GetInt32()).ToList();
        Search(lists, queries, t);
    }
}

// Streaming quantiles with a KLL-style sketch: compactors of k items stacked in levels. Level h
// holds items that each stand for 2^h items of the stream. When a level is full it is sorted, every
// other item is kept, from a random first position, and the kept items move up a level with double
// the weight. The median or the 99th percentile is then read off the weighted items in order.
//
// Every compaction at level h moves any rank by at most 2^h, so the sum of those weights is a
// bound on the rank error that holds for every stream; the random offsets make most errors cancel.
using System.Text.Json;
using Algoviz;

namespace Topics.Hashing;

public static class StreamingQuantiles
{
    /// <summary>Levels of at most k items; an item at level h weighs 2^h. k is even.</summary>
    public sealed class Sketch(int k, TracedPlane plane, Prng prng, bool randomOffsets, Tracer t)
    {
        public readonly List<List<(int Value, int Point)>> Levels = [[]]; // each item: (value, point on the plane)
        public int Bound; // the most any rank can be off by: the weight of every compaction so far

        public int Size() => Levels.Sum(level => level.Count);

        public void Insert(int value)
        {
            Levels[0].Add((value, plane.Add(value, 0.0)));
            int h = 0;
            while (Levels[h].Count >= k)
            {
                Compact(h);
                h++;
            }
        }

        /// <summary>Sort a full level, keep every other item from a random start and move those up a level.</summary>
        public void Compact(int h)
        {
            var items = Levels[h].OrderBy(item => item.Value).ThenBy(item => item.Point).ToList(); // the same order in every language
            int offset = randomOffsets ? prng.NextInt(2) : 0;
            var kept = new List<(int Value, int Point)>();
            var dropped = new List<int>();
            for (int i = offset; i < items.Count; i += 2) kept.Add(items[i]);
            for (int i = 1 - offset; i < items.Count; i += 2) dropped.Add(items[i].Point);
            t.Set("compaction", $"level {h}: keep positions {offset}, {offset + 2}, {offset + 4}, ...");
            plane.MarkAll(dropped, "rejected");
            plane.RemoveAll(dropped);
            if (h + 1 == Levels.Count) Levels.Add([]);
            foreach (var (value, point) in kept) plane.Move(point, value, h + 1.0);
            Levels[h] = [];
            Levels[h + 1].AddRange(kept);
            Bound += 1 << h;
            t.Set("rank error bound", Bound);
        }

        /// <summary>Every stored item as (value, weight, point), in order of value; ties by level, then point.</summary>
        public List<(int Value, int Weight, int Point)> Weighted()
        {
            var items = new List<(int Value, int Level, int Point)>();
            for (int h = 0; h < Levels.Count; h++)
            {
                foreach (var (value, point) in Levels[h]) items.Add((value, h, point));
            }
            return items.OrderBy(item => item.Value).ThenBy(item => item.Level).ThenBy(item => item.Point)
                .Select(item => (item.Value, 1 << item.Level, item.Point)).ToList();
        }

        /// <summary>The estimated number of stream items at or below the value.</summary>
        public int Rank(int value) => Weighted().Where(item => item.Value <= value).Sum(item => item.Weight);

        /// <summary>The first stored item whose weighted rank reaches percent% of n, and its point.</summary>
        public (int Value, int Point) Quantile(int percent, int n)
        {
            int total = 0;
            foreach (var (value, weight, point) in Weighted())
            {
                total += weight;
                if (total * 100 >= percent * n) return (value, point);
            }
            throw new InvalidOperationException("the weights add up to less than n");
        }
    }

    /// <summary>The highest level n items can reach: level h appears once k items of weight 2^(h-1) have been seen.</summary>
    public static int TopLevel(int k, int n)
    {
        int h = 0;
        while (k * (1 << h) <= n) h++;
        return h;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int k = input.GetProperty("k").GetInt32();
        var stream = input.GetProperty("stream").EnumerateArray().Select(v => v.GetInt32()).ToList();
        int n = stream.Count;
        t.Legend("rejected", "Discarded");
        t.Legend("path", "Sketch answer");
        t.Legend("target", "Exact answer");
        int levels = TopLevel(k, n);
        double top = levels + 0.5;
        TracedPlane plane = t.Plane("sketch", JsonSerializer.SerializeToElement(new
        {
            x_min = 0, x_max = 1000, y_min = -0.5, y_max = top, x_label = "value", y_label = "level",
        }));
        TracedPlot memory = t.Plot("memory", ["stream", "sketch"], "items seen", "items stored", steps: ["sketch"]);
        var sketch = new Sketch(k, plane, new Prng(input.GetProperty("seed").GetUInt64()),
            input.GetProperty("random_offsets").GetBoolean(), t);
        var seen = new List<int>(); // the whole stream, which the sketch exists to avoid keeping: for comparison only
        foreach (int value in stream)
        {
            sketch.Insert(value);
            seen.Add(value);
            memory.Add("stream", seen.Count, seen.Count);
            memory.Add("sketch", seen.Count, sketch.Size());
        }

        var ordered = seen.OrderBy(v => v).ToList();
        foreach (JsonElement query in input.GetProperty("queries").EnumerateArray())
        {
            int percent = query.GetInt32();
            var (value, point) = sketch.Quantile(percent, n);
            int exact = ordered[(percent * n + 99) / 100 - 1];
            plane.Path("sketch answer", [(value, -0.5), (value, top)], state: "path");
            plane.Path("exact answer", [(exact, -0.5), (exact, top)], state: "target");
            plane.Probe(point);
            int estimated = sketch.Rank(value);
            int trueRank = seen.Count(v => v <= value);
            t.Note($"p{percent}: the sketch says {value}, exactly it is {exact}. Rank of {value}: " +
                   $"{estimated} in the sketch, {trueRank} in the stream, off by {Math.Abs(estimated - trueRank)} " +
                   $"(bound {sketch.Bound})");
        }
        t.Note($"{n} items seen, {sketch.Size()} stored");
    }
}

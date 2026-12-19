// Hedged requests: a service usually answers quickly and now and then very slowly. Send a request, and
// if no answer has come after a short delay send a second copy and take whichever answers first. The
// slow tail of the latency distribution all but disappears, for a few percent more requests when the
// delay is a high percentile of the usual latency. The service is a stand-in: every latency is drawn from
// the shared Prng, and a slow period makes every copy slow.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class HedgedRequests
{
    private const int Detailed = 10; // requests drawn on the timeline
    private static readonly int[] Charted = [50, 55, 60, 65, 70, 75, 80, 85, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 100]; // percentiles on the chart
    private const int P50 = 0, P95 = 1, P99 = 2, Copies = 3; // the columns of the summary table
    public const int NoHedge = -1;

    /// <summary>A stand-in for one call to the service: how long it takes to answer, in milliseconds.
    /// Most calls are fast; `slow_percent` of them, and all of them during a slow period, are slow.</summary>
    public static int ServiceLatency(JsonElement spec, bool slowPeriod, Prng prng)
    {
        bool slow = prng.NextInt(100) < spec.GetProperty("slow_percent").GetInt32();
        if (slow || slowPeriod)
        {
            int slowFrom = spec.GetProperty("slow_from").GetInt32();
            return slowFrom + prng.NextInt(spec.GetProperty("slow_to").GetInt32() - slowFrom + 1);
        }
        int fastFrom = spec.GetProperty("fast_from").GetInt32();
        return fastFrom + prng.NextInt(spec.GetProperty("fast_to").GetInt32() - fastFrom + 1);
    }

    /// <summary>The p-th percentile by nearest rank: the smallest value with at least p percent of the
    /// values at or below it.</summary>
    public static int Percentile(IReadOnlyList<int> values, int p)
    {
        int[] ordered = values.ToArray();
        Array.Sort(ordered);
        int rank = (p * ordered.Length + 99) / 100;
        return ordered[Math.Max(rank, 1) - 1];
    }

    /// <summary>When the answer arrives if a second copy goes out `delay` after the first, unless the
    /// first has answered by then.</summary>
    public static int Hedged(int first, int second, int delay)
    {
        if (delay == NoHedge || first <= delay)
        {
            return first;
        }
        return Math.Min(first, delay + second);
    }

    /// <summary>Draw up to Detailed requests from `start` on, one to a row: each copy as a line from when
    /// it is sent to when it would answer, and a diamond where the answer that is used arrives.</summary>
    private static void DrawTimeline(TracedPlane plane, int[] first, int[] second, int delay, int start, Tracer t)
    {
        double right = plane.XMax;
        int count = Math.Min(Detailed, first.Length - start);
        if (delay > 0)
        {
            plane.Path("hedge delay", [((double)delay, 0.4), ((double)delay, Detailed + 0.6)], false, "pivot");
        }
        bool explained = false;
        for (int k = 0; k < count; k++)
        {
            int i = start + k;
            double y = Detailed - k;
            plane.Path($"request {i + 1}", [(0.0, y), (Math.Min((double)first[i], right), y)], false, "active");
            int answer = Hedged(first[i], second[i], delay);
            if (delay != NoHedge && first[i] > delay)
            {
                plane.Path($"second copy of request {i + 1}",
                    [((double)delay, y - 0.35), (Math.Min((double)(delay + second[i]), right), y - 0.35)], false,
                    "frontier");
            }
            bool wonBySecond = answer < first[i];
            int point = plane.Add(Math.Min((double)answer, right), wonBySecond ? y - 0.35 : y, $"{answer} ms", "diamond");
            plane.Mark(point, "done");
            if (wonBySecond && !explained && delay > 0)
            {
                explained = true;
                t.Note($"Request {i + 1}: no answer after {delay} ms, so a second copy goes out. It answers at "
                    + $"{answer} ms; the first copy would have taken {first[i]} ms");
            }
        }
    }

    /// <summary>Draw the latency at each charted percentile, without hedging and with it.</summary>
    private static void DrawPercentiles(TracedPlot chart, int[] plain, int[] raced, bool hedging)
    {
        foreach (int p in Charted)
        {
            chart.Add("without hedging", p, (double)Percentile(plain, p));
            if (hedging)
            {
                chart.Add("with hedging", p, (double)Percentile(raced, p));
            }
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "First copy");
        t.Legend("frontier", "Second copy");
        t.Legend("done", "The answer that is used");
        t.Legend("pivot", "Hedge delay");
        int n = input.GetProperty("requests").GetInt32();
        int slowFrom = input.GetProperty("slow_period_from").GetInt32();
        int slowTo = input.GetProperty("slow_period_to").GetInt32();
        JsonElement service = input.GetProperty("service");
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        var first = new int[n];
        var second = new int[n];
        for (int i = 0; i < n; i++)
        {
            bool slowPeriod = slowFrom <= i && i < slowTo;
            first[i] = ServiceLatency(service, slowPeriod, prng);
            second[i] = ServiceLatency(service, slowPeriod, prng);
        }

        // When to send the second copy: a fixed delay, or a percentile of what one copy takes.
        int delay = input.GetProperty("hedge_delay").GetInt32();
        int hedgePercentile = input.GetProperty("hedge_percentile").GetInt32();
        if (hedgePercentile > 0)
        {
            delay = Percentile(first, hedgePercentile);
            t.Set("hedge delay (ms)", delay);
            t.Note($"{hedgePercentile}% of single requests answer within {delay} ms: wait that long before "
                + "sending a second copy");
        }
        else if (delay != NoHedge)
        {
            t.Set("hedge delay (ms)", delay);
        }
        var raced = new int[n];
        for (int i = 0; i < n; i++)
        {
            raced[i] = Hedged(first[i], second[i], delay);
        }

        TracedPlane plane = t.Plane("timeline", input.GetProperty("plane"));
        DrawTimeline(plane, first, second, delay, input.GetProperty("detail_from").GetInt32(), t);

        t.Set("requests", n);
        bool hedging = delay != NoHedge;
        string[] rows = hedging ? ["without hedging", "with hedging"] : ["without hedging"];
        TracedPlot chart = t.Plot("latency by percentile", rows, "percentile", "milliseconds");
        t.Note($"The chart reads percentiles off all {n} requests: the point above 95 is the time within which 95% of "
            + "them were answered. The slow tail is the climb at the right-hand end");
        DrawPercentiles(chart, first, raced, hedging);

        TracedGrid summary = t.Table("summary", rows, ["p50", "p95", "p99", "copies sent"]);
        summary.Set(0, P50, Percentile(first, 50));
        summary.Set(0, P95, Percentile(first, 95));
        summary.Set(0, P99, Percentile(first, 99));
        summary.Set(0, Copies, n);
        if (delay == NoHedge)
        {
            t.Note($"Half the requests answer within {Percentile(first, 50)} ms, but one in a hundred takes "
                + $"{Percentile(first, 99)} ms or more: the tail, not the median, is what a user of many calls feels");
            return;
        }
        int extra = 0;
        int wasted = 0; // second copies sent during the slow period
        for (int i = 0; i < n; i++)
        {
            if (first[i] > delay)
            {
                extra++;
                if (slowFrom <= i && i < slowTo)
                {
                    wasted++;
                }
            }
        }
        summary.Set(1, P50, Percentile(raced, 50));
        summary.Set(1, P95, Percentile(raced, 95));
        summary.Set(1, P99, Percentile(raced, 99));
        summary.Set(1, Copies, n + extra);
        t.Set("extra load", $"{(200 * extra + n) / (2 * n)}%");
        int before = Percentile(first, 50);
        int after = Percentile(raced, 50);
        string median = after == before ? $"stays at {after} ms" : $"goes from {before} ms to {after} ms";
        t.Note($"{extra} second copies for {n} requests. The 99th percentile goes from {Percentile(first, 99)} ms to "
            + $"{Percentile(raced, 99)} ms and the median {median}");
        if (wasted > 0)
        {
            t.Note($"{wasted} of the second copies went out during the slow period, when a second copy is as slow as the "
                + "first: they bought almost nothing and added load to a service already in trouble");
        }
    }
}

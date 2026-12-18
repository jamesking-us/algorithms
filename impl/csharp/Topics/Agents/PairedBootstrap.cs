// Paired bootstrap: two systems were scored pass or fail on the same eval tasks, and one passed more.
// To see how far that difference could be an accident of which tasks were in the set, draw a new set of
// the same size from the tasks, with replacement, many times, and recompute the difference each time. The
// spread of those differences gives a confidence interval, and the share of resamples in which the first
// system is ahead says how sure the ranking is. The unpaired version draws the tasks separately for each
// system, which throws away the fact that both met the same tasks. The outcomes are illustrative, made by
// a stated rule from the shared Prng.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class PairedBootstrap
{
    private const int Bins = 17; // bars of the histogram
    private const int Tasks = 0, Drawn = 1; // the columns of the outcomes table
    private const int Detailed = 4; // resamples shown one at a time

    /// <summary>Illustrative data, not measurements: every task has a difficulty from 0 to 99, and a
    /// system passes it when its skill, moved up or down by as much as `luck`, is above the difficulty.
    /// Both systems meet the same difficulty, which is what makes their outcomes go together.</summary>
    public static (int[] A, int[] B) MakeOutcomes(int tasks, int skillA, int skillB, int luck, Prng prng)
    {
        var a = new int[tasks];
        var b = new int[tasks];
        for (int task = 0; task < tasks; task++)
        {
            int difficulty = prng.NextInt(100);
            int luckA = prng.NextInt(2 * luck + 1) - luck;
            int luckB = prng.NextInt(2 * luck + 1) - luck;
            a[task] = skillA + luckA > difficulty ? 1 : 0;
            b[task] = skillB + luckB > difficulty ? 1 : 0;
        }
        return (a, b);
    }

    /// <summary>The four numbers the table shows. Paired, the tasks sorted by what the two systems did:
    /// both passed, only A, only B, both failed. Unpaired, each system on its own: A passed, A failed, B
    /// passed, B failed.</summary>
    public static int[] CountOutcomes(int[] a, int[] b, bool paired)
    {
        var counts = new int[4];
        for (int i = 0; i < a.Length; i++)
        {
            if (paired)
            {
                counts[2 * (1 - a[i]) + (1 - b[i])]++;
            }
            else
            {
                counts[1 - a[i]]++;
                counts[3 - b[i]]++;
            }
        }
        return counts;
    }

    /// <summary>Draw as many tasks as there are, with replacement, and count the outcomes among the
    /// draws, in the order of <see cref="CountOutcomes"/>. Paired, both systems are scored on the same
    /// draws; unpaired, each gets draws of its own.</summary>
    public static int[] Resample(int[] a, int[] b, bool paired, Prng prng)
    {
        int n = a.Length;
        var drawn = new int[4];
        for (int draw = 0; draw < n; draw++)
        {
            int i = prng.NextInt(n);
            if (paired)
            {
                drawn[2 * (1 - a[i]) + (1 - b[i])]++;
            }
            else
            {
                int j = prng.NextInt(n);
                drawn[1 - a[i]]++;
                drawn[3 - b[j]]++;
            }
        }
        return drawn;
    }

    /// <summary>A's passes minus B's. Tasks both passed or both failed cancel, so paired it is "only A"
    /// minus "only B".</summary>
    public static int Difference(int[] counts, bool paired) => paired ? counts[1] - counts[2] : counts[0] - counts[2];

    /// <summary>The bar a difference falls in: bar 0 starts at `low` and every bar is `width` tasks
    /// wide. Differences beyond the ends go in the end bars.</summary>
    public static int BinOf(int value, int low, int width) => value < low ? 0 : Math.Min((value - low) / width, Bins - 1);

    /// <summary>Resample `resamples` times. Return the bounds of the middle 95% of the differences, in
    /// how many resamples A was ahead, and in how many the two were level.</summary>
    public static (int Lower, int Upper, int Ahead, int Level) Bootstrap(int[] a, int[] b, bool paired, int resamples,
        int low, int width, Prng prng, TracedArray bars, TracedGrid outcomes, Tracer t)
    {
        int n = a.Length;
        var tally = new int[2 * n + 1]; // tally[d + n] counts the resamples with difference d
        var heights = new int[Bins];
        int batch = Math.Max(resamples / 10, 1);
        for (int r = 0; r < resamples; r++)
        {
            int[] drawn = Resample(a, b, paired, prng);
            int d = Difference(drawn, paired);
            tally[d + n]++;
            heights[BinOf(d, low, width)]++;
            if (r < Detailed) // the first few, in full
            {
                for (int row = 0; row < 4; row++)
                {
                    outcomes.Set(row, Drawn, drawn[row]);
                }
                t.Set("difference in this resample", d);
            }
            if (r < Detailed || (r + 1) % batch == 0 || r + 1 == resamples)
            {
                t.Set("resamples", r + 1);
                for (int k = 0; k < Bins; k++)
                {
                    if (heights[k] != bars.Peek(k))
                    {
                        bars.Set(k, heights[k]);
                    }
                }
            }
        }
        // The middle 95%: step over the lowest and the highest 2.5% of the sorted differences.
        int skip = resamples * 25 / 1000;
        int lower = -n;
        int below = tally[0];
        while (below <= skip)
        {
            lower++;
            below += tally[lower + n];
        }
        int upper = n;
        int above = tally[2 * n];
        while (above <= skip)
        {
            upper--;
            above += tally[upper + n];
        }
        int ahead = 0;
        for (int d = 1; d <= n; d++)
        {
            ahead += tally[d + n];
        }
        return (lower, upper, ahead, tally[n]);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Counts towards the difference");
        t.Legend("pivot", "No difference");
        int n = input.GetProperty("tasks").GetInt32();
        bool paired = input.GetProperty("paired").GetBoolean();
        int resamples = input.GetProperty("resamples").GetInt32();
        int low = input.GetProperty("low").GetInt32();
        int width = input.GetProperty("bin").GetInt32();
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        var (a, b) = MakeOutcomes(n, input.GetProperty("skill_a").GetInt32(), input.GetProperty("skill_b").GetInt32(),
            input.GetProperty("luck").GetInt32(), prng);
        string[] rows = paired
            ? ["both pass", "only A", "only B", "both fail"]
            : ["A passes", "A fails", "B passes", "B fails"];
        TracedGrid outcomes = t.Table("outcomes", rows, ["tasks", "drawn"]);
        int[] counts = CountOutcomes(a, b, paired);
        for (int row = 0; row < 4; row++)
        {
            outcomes.Set(row, Tasks, counts[row]);
        }
        outcomes.Mark(paired ? 1 : 0, Tasks, "active");
        outcomes.Mark(2, Tasks, "active");
        int observed = Difference(counts, paired);
        t.Set("observed difference", observed);
        TracedArray bars = t.Array("differences", new int[Bins]);
        bars.Mark(BinOf(0, low, width), "pivot");
        t.Note($"Each bar counts the resamples whose difference falls in a range {width} "
            + $"{(width == 1 ? "task" : "tasks")} wide. Bar 0 starts at {low}, and the marked bar holds a "
            + "difference of zero");
        var (lower, upper, ahead, level) = Bootstrap(a, b, paired, resamples, low, width, prng, bars, outcomes, t);
        bars.Range("95%", BinOf(lower, low, width), BinOf(upper, low, width));
        t.Set("interval", $"{lower} to {upper}");
        t.Set("A ahead", ahead);
        int passesA = paired ? counts[0] + counts[1] : counts[0];
        int passesB = paired ? counts[0] + counts[2] : counts[2];
        string verdict = lower <= 0 && 0 <= upper
            ? "the interval includes 0, so this eval cannot tell the two apart"
            : "the interval excludes 0, so the difference is unlikely to be an accident of the task set";
        t.Note($"A passes {passesA} of {n} tasks and B {passesB}: {observed} apart. In {ahead} of {resamples} "
            + $"{(paired ? "paired" : "unpaired")} resamples A is ahead ({level} level), and 95% of the differences lie "
            + $"from {lower} to {upper} tasks: {verdict}");
    }
}

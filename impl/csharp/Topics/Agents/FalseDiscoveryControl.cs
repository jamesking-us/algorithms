// False discovery control: a new version is compared with the old one on many metrics at once, and each
// comparison gives a p-value. Testing every one at 0.05 finds differences that are not there; Bonferroni
// divides the threshold by the number of tests and misses real ones; Benjamini-Hochberg sorts the
// p-values and compares the k-th smallest with k times the Bonferroni threshold, which bounds the share
// of false discoveries among what it declares. The pass and fail results are illustrative, made by a
// stated rule from the shared Prng, and which metrics really changed is known only because of that.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class FalseDiscoveryControl
{
    private const string Names = "ABCDEFGHIJKLMNOPQRST";

    // The rows of the table.
    private const int Real = 0, OldOnly = 1, NewOnly = 2, PValue = 3, Rank = 4, Plain = 5, Bonferroni = 6, Hochberg = 7;

    /// <summary>Illustrative data, not measurements: run both versions on `tasks` tasks for one metric. A
    /// task has a difficulty from 0 to 99, and a version passes when its skill, moved up or down by as
    /// much as `luck`, is above it; the new version's skill is higher by `lift`. Return how many tasks
    /// only the old version passed and how many only the new one.</summary>
    public static (int OldOnly, int NewOnly) Disagreements(int tasks, int skill, int lift, int luck, Prng prng)
    {
        int oldOnly = 0;
        int newOnly = 0;
        for (int task = 0; task < tasks; task++)
        {
            int difficulty = prng.NextInt(100);
            int luckOld = prng.NextInt(2 * luck + 1) - luck;
            int luckNew = prng.NextInt(2 * luck + 1) - luck;
            bool oldPasses = skill + luckOld > difficulty;
            bool newPasses = skill + lift + luckNew > difficulty;
            if (oldPasses && !newPasses)
            {
                oldOnly++;
            }
            else if (newPasses && !oldPasses)
            {
                newOnly++;
            }
        }
        return (oldOnly, newOnly);
    }

    /// <summary>The exact two-sided sign test on the tasks where the versions disagree: if neither were
    /// better, each disagreement would go either way like a fair coin. The p-value is the chance that a
    /// fair coin splits them at least this unevenly.</summary>
    public static double SignTest(int oldOnly, int newOnly)
    {
        int n = oldOnly + newOnly;
        int larger = Math.Max(oldOnly, newOnly);
        double term = 1.0;
        for (int i = 0; i < n; i++)
        {
            term *= 0.5; // the chance of all n going one way
        }
        double tail = 0.0;
        for (int j = n; j >= larger; j--)
        {
            tail += term;
            term = term * j / (n - j + 1); // from "j go one way" to "j - 1 go one way"
        }
        return Math.Min(2.0 * tail, 1.0);
    }

    /// <summary>The metrics in order of p-value, smallest first; of two equal ones the earlier metric
    /// first.</summary>
    public static List<int> ByPValue(IReadOnlyList<double> p)
    {
        var order = new List<int>();
        for (int i = 0; i < p.Count; i++)
        {
            int place = order.Count;
            while (place > 0 && p[order[place - 1]] > p[i])
            {
                place--;
            }
            order.Insert(place, i);
        }
        return order;
    }

    /// <summary>Is p at most k times the Bonferroni threshold alpha / m? Written without the division.</summary>
    public static bool Within(double p, int k, int m, double alpha) => p * m <= k * alpha;

    /// <summary>The Benjamini-Hochberg step-up: the largest rank k whose p-value is within k times the
    /// Bonferroni threshold. Every metric up to that rank is declared, including any that are above
    /// their own line. Returns 0 when no rank qualifies.</summary>
    public static int HochbergCutoff(IReadOnlyList<double> p, IReadOnlyList<int> order, double alpha, TracedPlane plane,
        int[] points)
    {
        int m = p.Count;
        for (int k = m; k > 0; k--)
        {
            plane.Probe(points[order[k - 1]]);
            if (Within(p[order[k - 1]], k, m, alpha))
            {
                return k;
            }
        }
        return 0;
    }

    /// <summary>Show one method's verdicts. Return how many metrics it declared, how many of those did
    /// not really change, and how many real changes it missed.</summary>
    private static (int Found, int Wrong, int Missed) Declare(TracedGrid table, int row, bool[] declared, int[] real)
    {
        int found = 0;
        int wrong = 0;
        int missed = 0;
        for (int i = 0; i < declared.Length; i++)
        {
            if (declared[i])
            {
                found++;
                table.SetText(row, i, "yes");
                if (real[i] == 1)
                {
                    table.Mark(row, i, "done");
                }
                else
                {
                    wrong++;
                    table.Mark(row, i, "target");
                }
            }
            else if (real[i] == 1)
            {
                missed++;
                table.SetText(row, i, "miss");
                table.Mark(row, i, "frontier");
            }
        }
        return (found, wrong, missed);
    }

    private static string Summary((int Found, int Wrong, int Missed) v) =>
        $"{v.Found} declared, {v.Wrong} false, {v.Missed} missed";

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("path", "Really changed");
        t.Legend("done", "Declared, and real");
        t.Legend("target", "Declared, but nothing changed: a false discovery");
        t.Legend("frontier", "A real change that was missed");
        t.Legend("visited", "Uncorrected line");
        t.Legend("tree", "Bonferroni line");
        t.Legend("pivot", "Benjamini-Hochberg line");
        int[] real = input.GetProperty("real").EnumerateArray().Select(x => x.GetInt32()).ToArray();
        int[] given = input.GetProperty("given").EnumerateArray().Select(x => x.GetInt32()).ToArray();
        int m = real.Length;
        double alpha = input.GetProperty("alpha").GetInt32() / 100.0;
        string[] names = Enumerable.Range(0, m).Select(i => Names[i].ToString()).ToArray();
        TracedGrid table = t.Table("metrics",
            ["really changed", "only old passes", "only new passes", "p-value (%)", "rank", "uncorrected", "Bonferroni",
                "Benjamini-Hochberg"], names);
        TracedPlane plane = t.Plane("sorted p-values", input.GetProperty("plane"));
        double top = plane.YMax;

        // One p-value per metric.
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        var p = new List<double>();
        for (int i = 0; i < m; i++)
        {
            if (real[i] == 1)
            {
                table.SetText(Real, i, "yes");
                table.Mark(Real, i, "path");
            }
            if (given.Length > 0)
            {
                p.Add(given[i] / 10000.0);
            }
            else
            {
                var (oldOnly, newOnly) = Disagreements(input.GetProperty("tasks").GetInt32(),
                    input.GetProperty("skill").GetInt32(), real[i] == 1 ? input.GetProperty("lift").GetInt32() : 0,
                    input.GetProperty("luck").GetInt32(), prng);
                table.Set(OldOnly, i, oldOnly);
                table.Set(NewOnly, i, newOnly);
                p.Add(SignTest(oldOnly, newOnly));
            }
            double percent = 100.0 * p[i];
            if (percent < 0.01)
            {
                table.SetText(PValue, i, "<.01");
            }
            else if (percent < 10.0)
            {
                table.SetReal(PValue, i, (int)(percent * 100.0 + 0.5) / 100.0); // two decimal places
            }
            else
            {
                table.Set(PValue, i, (int)(percent + 0.5));
            }
        }

        // Sort them, and draw each against its rank with the three lines it may be held to.
        List<int> order = ByPValue(p);
        plane.Path("uncorrected line", [(0.0, 100.0 * alpha), (m + 1.0, 100.0 * alpha)], false, "visited");
        plane.Path("Bonferroni line", [(0.0, 100.0 * alpha / m), (m + 1.0, 100.0 * alpha / m)], false, "tree");
        plane.Path("Benjamini-Hochberg line", [(0.0, 0.0), ((double)m, 100.0 * alpha)], false, "pivot");
        var points = new int[m];
        int above = 0;
        for (int k = 1; k <= m; k++)
        {
            int i = order[k - 1];
            table.Set(Rank, i, k);
            double height = 100.0 * p[i];
            if (height > top)
            {
                height = top;
                above++;
            }
            points[i] = plane.Add(k, height, names[i]);
            if (real[i] == 1)
            {
                plane.Mark(points[i], "path");
            }
        }
        if (above > 0)
        {
            t.Note($"The {above} largest p-values are above the top of the chart and sit on its upper edge");
        }

        bool[] plain = Enumerable.Range(0, m).Select(i => Within(p[i], m, m, alpha)).ToArray();
        t.Set("uncorrected", Summary(Declare(table, Plain, plain, real)));

        bool[] bonferroni = Enumerable.Range(0, m).Select(i => Within(p[i], 1, m, alpha)).ToArray();
        t.Set("Bonferroni", Summary(Declare(table, Bonferroni, bonferroni, real)));

        int cutoff = HochbergCutoff(p, order, alpha, plane, points);
        t.Set("Benjamini-Hochberg cutoff rank", cutoff);
        var hochberg = new bool[m];
        int rescued = 0;
        for (int k = 1; k <= cutoff; k++)
        {
            hochberg[order[k - 1]] = true;
            if (!Within(p[order[k - 1]], k, m, alpha))
            {
                rescued++;
            }
        }
        t.Set("Benjamini-Hochberg", Summary(Declare(table, Hochberg, hochberg, real)));
        if (cutoff == 0)
        {
            t.Note("Walking down from the largest p-value, none is under the sloping line at its own rank: "
                + "Benjamini-Hochberg declares nothing");
        }
        else if (rescued > 0)
        {
            t.Note($"The p-value at rank {cutoff} is the largest one under the sloping line, so everything up to rank "
                + $"{cutoff} is declared, including {rescued} above the line at {(rescued == 1 ? "its" : "their")} "
                + "own rank");
        }
        else
        {
            t.Note($"The p-value at rank {cutoff} is the largest one under the sloping line, so the {cutoff} smallest "
                + "are declared");
        }
    }
}

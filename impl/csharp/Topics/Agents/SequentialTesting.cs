// Sequential testing: compare two systems one task at a time with Wald's sequential probability ratio
// test. Only the tasks on which the two disagree carry evidence. Each one moves the log likelihood ratio
// between "B is no better" (B wins half the disagreements) and "B is better by the stated margin" up or
// down by a fixed step, and the test stops as soon as the ratio crosses a boundary set by the two error
// rates. The second mode shows the mistake this replaces: running an ordinary fixed-size test after every
// task and stopping the first time it says "significant". The outcomes are illustrative, made by a stated
// rule from the shared Prng.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class SequentialTesting
{
    private const int OnlyA = 1, OnlyB = 2; // rows of the outcomes table, between "both pass" and "both fail"
    public const int Better = 1, NoBetter = -1, Undecided = 0; // how a test ends
    private const int Peeking = 0, Once = 1, Sequential = 2; // the rows of the table of experiments
    private const int FixedCap = 600; // the largest fixed-size test searched for

    /// <summary>Illustrative data, not measurements: the task has a difficulty from 0 to 99, and a system
    /// passes it when its skill, moved up or down by as much as `luck`, is above the difficulty.</summary>
    public static (int A, int B) RunTask(int skillA, int skillB, int luck, Prng prng)
    {
        int difficulty = prng.NextInt(100);
        int luckA = prng.NextInt(2 * luck + 1) - luck;
        int luckB = prng.NextInt(2 * luck + 1) - luck;
        return (skillA + luckA > difficulty ? 1 : 0, skillB + luckB > difficulty ? 1 : 0);
    }

    /// <summary>The chance of k or more successes in n tries that each succeed with chance p: the sum of
    /// the binomial terms from n down to k, each made from the one above it.</summary>
    public static double UpperTail(int n, int k, double p)
    {
        double term = 1.0;
        for (int i = 0; i < n; i++)
        {
            term *= p; // p^n, the chance that every try succeeds
        }
        double total = 0.0;
        for (int j = n; j >= k; j--)
        {
            total += term;
            term = term * j / (n - j + 1) * (1.0 - p) / p;
        }
        return total;
    }

    /// <summary>The smallest number of disagreements at which a test planned in advance has the same two
    /// error rates: it calls B better when B wins at least c of n, with c the smallest count that chance
    /// alone reaches with probability at most alpha, and it must then catch a real margin with
    /// probability at least 1 - beta. Returns 0 if none up to FixedCap does.</summary>
    public static int FixedSize(double p1, double alpha, double beta)
    {
        for (int n = 1; n <= FixedCap; n++)
        {
            // Walk c down from n while the chance of c or more wins by luck stays within alpha.
            double nullTerm = 1.0;
            double realTerm = 1.0;
            for (int i = 0; i < n; i++)
            {
                nullTerm *= 0.5;
                realTerm *= p1;
            }
            double nullTail = 0.0;
            double power = 0.0;
            int c = n;
            while (c >= 0 && nullTail + nullTerm <= alpha)
            {
                nullTail += nullTerm;
                power += realTerm;
                nullTerm = nullTerm * c / (n - c + 1);
                realTerm = realTerm * c / (n - c + 1) * (1.0 - p1) / p1;
                c--;
            }
            if (power >= 1.0 - beta)
            {
                return n;
            }
        }
        return 0;
    }

    /// <summary>Wald's test between "B wins half the disagreements" and "B wins p1 of them".</summary>
    public sealed class Sprt(double p1, double alpha, double beta)
    {
        public double Win { get; } = Fmath.Log(p1 / 0.5); // what a disagreement B wins adds to the ratio
        public double Loss { get; } = Fmath.Log((1.0 - p1) / 0.5); // what one A wins adds: a negative number
        public double Accept { get; } = Fmath.Log((1.0 - beta) / alpha); // at or above this: B is better
        public double Reject { get; } = Fmath.Log(beta / (1.0 - alpha)); // at or below this: B is no better
        public double Ratio { get; private set; }

        /// <summary>Take in one task and say whether the test has ended.</summary>
        public int Update(int a, int b)
        {
            if (b > a)
            {
                Ratio += Win;
            }
            else if (a > b)
            {
                Ratio += Loss;
            }
            if (Ratio >= Accept)
            {
                return Better;
            }
            if (Ratio <= Reject)
            {
                return NoBetter;
            }
            return Undecided;
        }
    }

    /// <summary>A probability to three decimal places, written the same way in every language.</summary>
    public static string Thousandths(double value)
    {
        int shown = (int)(value * 1000.0 + 0.5);
        string digits = (shown % 1000).ToString();
        while (digits.Length < 3)
        {
            digits = "0" + digits;
        }
        return (shown / 1000).ToString() + "." + digits;
    }

    /// <summary>Run tasks until the ratio crosses a boundary or the limit is reached. Return the verdict,
    /// the tasks used, and how many disagreements went to A and to B.</summary>
    public static (int Verdict, int Tasks, int WinsA, int WinsB) SequentialTest(Sprt sprt, int limit, int skillA,
        int skillB, int luck, Prng prng, TracedGrid outcomes, TracedPlot chart)
    {
        var counts = new int[4];
        int verdict = Undecided;
        int tasks = 0;
        while (tasks < limit && verdict == Undecided)
        {
            var (a, b) = RunTask(skillA, skillB, luck, prng);
            tasks++;
            int row = 2 * (1 - a) + (1 - b);
            counts[row]++;
            outcomes.Set(row, 0, counts[row]);
            verdict = sprt.Update(a, b);
            chart.Add("evidence", tasks, sprt.Ratio);
        }
        return (verdict, tasks, counts[OnlyA], counts[OnlyB]);
    }

    private static void ShowSequential(JsonElement input, Tracer t)
    {
        t.Legend("active", "A disagreement: counts as evidence");
        double alpha = input.GetProperty("alpha").GetInt32() / 100.0;
        double beta = input.GetProperty("beta").GetInt32() / 100.0;
        double p1 = input.GetProperty("margin").GetInt32() / 100.0;
        int limit = input.GetProperty("limit").GetInt32();
        var sprt = new Sprt(p1, alpha, beta);
        TracedGrid outcomes = t.Table("outcomes", ["both pass", "only A", "only B", "both fail"], ["tasks"]);
        outcomes.Mark(OnlyA, 0, "active");
        outcomes.Mark(OnlyB, 0, "active");
        TracedPlot chart = t.Plot("log likelihood ratio", ["evidence", "B is better", "B is no better"], "task",
            "log likelihood ratio");
        chart.Add("B is better", 0, sprt.Accept);
        chart.Add("B is better", limit, sprt.Accept);
        chart.Add("B is no better", 0, sprt.Reject);
        chart.Add("B is no better", limit, sprt.Reject);
        chart.Add("evidence", 0, 0.0);
        int planned = FixedSize(p1, alpha, beta);
        t.Set("a fixed-size test needs (disagreements)", planned > 0 ? (object)planned : $"more than {FixedCap}");
        t.Note("Each task only B passes moves the evidence up, each task only A passes moves it down further, and "
            + "a task both pass or both fail leaves it where it is. The test stops at the first line it reaches");
        var (verdict, tasks, winsA, winsB) = SequentialTest(sprt, limit, input.GetProperty("skill_a").GetInt32(),
            input.GetProperty("skill_b").GetInt32(), input.GetProperty("luck").GetInt32(),
            new Prng(input.GetProperty("seed").GetUInt64()), outcomes, chart);
        t.Set("tasks used", tasks);
        t.Set("disagreements used", winsA + winsB);
        string split = $"{winsB} of the {winsA + winsB} disagreements went to B";
        if (verdict == Better)
        {
            t.Set("verdict", "B is better");
            t.Note($"After {tasks} tasks {split} and the evidence crosses the upper line: stop and call B better");
        }
        else if (verdict == NoBetter)
        {
            t.Set("verdict", "B is no better");
            t.Note($"After {tasks} tasks {split} and the evidence crosses the lower line: stop and call B no better");
        }
        else
        {
            t.Set("verdict", "undecided");
            t.Note($"The limit of {limit} tasks is reached with the evidence still between the lines: {split}, too "
                + "close to either claim to settle it");
        }
    }

    /// <summary>One experiment of `limit` tasks, read three ways. Return the task at which a peeker stops
    /// (0 if never), whether one test at the end calls B better, whether the sequential test does, and
    /// the p-value at the end. With a chart, the p-value is drawn after every disagreement.</summary>
    public static (int StoppedAt, bool Once, bool Sequential, double PValue) OneExperiment(int limit, int skillA,
        int skillB, int luck, double p1, double alpha, double beta, Prng prng, TracedPlot? chart)
    {
        var sprt = new Sprt(p1, alpha, beta);
        int sequential = Undecided;
        int winsA = 0;
        int winsB = 0;
        int stoppedAt = 0;
        double pValue = 1.0;
        for (int task = 1; task <= limit; task++)
        {
            var (a, b) = RunTask(skillA, skillB, luck, prng);
            if (sequential == Undecided)
            {
                sequential = sprt.Update(a, b);
            }
            if (a == b)
            {
                continue;
            }
            if (b > a)
            {
                winsB++;
            }
            else
            {
                winsA++;
            }
            // The ordinary test: how often would chance alone give B this many of the disagreements?
            pValue = UpperTail(winsA + winsB, winsB, 0.5);
            chart?.Add("p-value", task, pValue);
            if (stoppedAt == 0 && pValue < alpha)
            {
                stoppedAt = task;
            }
        }
        return (stoppedAt, pValue < alpha, sequential == Better, pValue);
    }

    private static void ShowPeeking(JsonElement input, Tracer t)
    {
        double alpha = input.GetProperty("alpha").GetInt32() / 100.0;
        double beta = input.GetProperty("beta").GetInt32() / 100.0;
        double p1 = input.GetProperty("margin").GetInt32() / 100.0;
        int limit = input.GetProperty("limit").GetInt32();
        int experiments = input.GetProperty("experiments").GetInt32();
        int skillA = input.GetProperty("skill_a").GetInt32();
        int skillB = input.GetProperty("skill_b").GetInt32();
        int luck = input.GetProperty("luck").GetInt32();
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        TracedPlot first = t.Plot("p-value in experiment 1", ["p-value", "threshold"], "task", "p-value");
        first.Add("threshold", 0, alpha);
        first.Add("threshold", limit, alpha);
        TracedGrid declared = t.Table("experiments that call B better",
            ["peek after every task", "one test at the end", "sequential test"], ["count", "percent"]);
        TracedPlot rate = t.Plot("called better (percent of experiments)", ["peeking", "one test", "sequential"],
            "experiments", "percent");
        var counts = new int[3];
        int[] shown = [-1, -1, -1];
        int batch = Math.Max(experiments / 15, 1);
        for (int e = 1; e <= experiments; e++)
        {
            var (stoppedAt, once, sequential, pValue) = OneExperiment(limit, skillA, skillB, luck, p1, alpha, beta, prng,
                e == 1 ? first : null);
            if (e == 1 && stoppedAt > 0)
            {
                t.Note($"Experiment 1: after task {stoppedAt} the p-value is below {Thousandths(alpha)}. Someone who "
                    + "checks after every task stops here and reports that B is better. Left to run, the same "
                    + $"experiment ends with p = {Thousandths(pValue)}");
            }
            else if (e == 1)
            {
                t.Note($"Experiment 1: the p-value never drops below {Thousandths(alpha)}, so checking after every "
                    + $"task changes nothing this time. It ends with p = {Thousandths(pValue)}");
            }
            if (stoppedAt > 0)
            {
                counts[Peeking]++;
            }
            if (once)
            {
                counts[Once]++;
            }
            if (sequential)
            {
                counts[Sequential]++;
            }
            if (e == 1 || e % batch == 0 || e == experiments)
            {
                t.Set("experiments", e);
                for (int row = 0; row < 3; row++)
                {
                    if (counts[row] != shown[row])
                    {
                        declared.Set(row, 0, counts[row]);
                        shown[row] = counts[row];
                    }
                }
                rate.Add("peeking", e, 100.0 * counts[Peeking] / e);
                rate.Add("one test", e, 100.0 * counts[Once] / e);
                rate.Add("sequential", e, 100.0 * counts[Sequential] / e);
            }
        }
        for (int row = 0; row < 3; row++)
        {
            declared.Set(row, 1, (200 * counts[row] + experiments) / (2 * experiments));
        }
        bool same = skillA == skillB;
        t.Note($"Of {experiments} experiments, checking after every task calls B better in {counts[Peeking]}, one test "
            + $"at the end in {counts[Once]} and the sequential test in {counts[Sequential]}. "
            + (same
                ? "The two systems are the same, so every one of those is a false alarm"
                : "The two systems really differ here, so these are not all false alarms"));
    }

    public static void Run(JsonElement input, Tracer t)
    {
        if (input.GetProperty("mode").GetString() == "peeking")
        {
            ShowPeeking(input, t);
        }
        else
        {
            ShowSequential(input, t);
        }
    }
}

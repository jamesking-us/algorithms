// Successive halving: give every configuration a small training budget, keep the best scoring part,
// multiply the budget and repeat, so that most of the budget goes to the configurations that look best.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class SuccessiveHalving
{
    /// <summary>
    /// The score a configuration would reach after some epochs of training, without measurement noise:
    /// it rises towards `final`, quickly at first, at a rate set by `speed`.
    /// </summary>
    public static double LearningCurve(double final, double speed, int epochs) =>
        final * (1.0 - Fmath.Exp(-speed * epochs));

    /// <summary>A score as a whole number, for a bar; never below zero.</summary>
    public static int Rounded(double score) => score > 0.0 ? (int)(score + 0.5) : 0;

    /// <summary>
    /// The configurations in order of score, best first; equal scores keep their order. An insertion sort.
    /// </summary>
    public static List<int> Ranked(IReadOnlyList<int> alive, IReadOnlyList<double> score)
    {
        List<int> order = [.. alive];
        for (int i = 1; i < order.Count; i++)
        {
            int moving = order[i];
            int j = i;
            while (j > 0 && score[order[j - 1]] < score[moving])
            {
                order[j] = order[j - 1];
                j--;
            }
            order[j] = moving;
        }
        return order;
    }

    /// <summary>
    /// Run the rungs until one configuration is left. Returns it, the epochs of training spent in all, and
    /// the epochs each configuration was given.
    ///
    /// Training resumes where it stopped, so a configuration that is kept only costs the epochs it has not
    /// had yet. At the full budget the best one left wins outright.
    /// </summary>
    public static (int Winner, int Spent, int[] Trained) Run(IReadOnlyList<double> finals,
        IReadOnlyList<double> speeds, double noise, int keepPercent, int minBudget, int growth, int maxBudget,
        Prng prng, Tracer t)
    {
        int count = finals.Count;
        TracedArray bars = t.Array("score", new int[count]);
        TracedPlot chart = t.Plot("budget", ["successive halving", "train all fully"], "rung", "epochs spent");
        double[] score = new double[count];
        int[] trained = new int[count]; // the epochs each configuration has had
        List<int> alive = Enumerable.Range(0, count).ToList();
        int budget = minBudget < maxBudget ? minBudget : maxBudget;
        int spent = 0;
        int rung = 0;
        while (true)
        {
            rung++;
            if (alive.Count == 1)
            {
                budget = maxBudget; // the last one left is trained to the end
            }
            t.Set("rung", rung);
            t.Set("epochs each", budget);
            foreach (int config in alive)
            {
                spent += budget - trained[config];
                trained[config] = budget;
                score[config] = LearningCurve(finals[config], speeds[config], budget) + noise * prng.NextGaussian();
                bars.Set(config, Rounded(score[config]));
            }
            t.Set("epochs spent", spent);
            chart.Add("successive halving", rung, spent);
            chart.Add("train all fully", rung, count * maxBudget);
            if (alive.Count == 1)
            {
                break;
            }
            int keep = alive.Count * keepPercent / 100;
            if (keep < 1 || budget == maxBudget)
            {
                keep = 1;
            }
            t.Note($"Rung {rung} is scored. Trained: {alive.Count}, kept: {keep}, eliminated: {alive.Count - keep}");
            List<int> order = Ranked(alive, score);
            bool[] kept = new bool[count];
            for (int position = 0; position < keep; position++)
            {
                kept[order[position]] = true;
            }
            foreach (int config in alive)
            {
                if (!kept[config])
                {
                    bars.Mark(config, "rejected");
                }
            }
            alive = alive.Where(config => kept[config]).ToList();
            if (alive.Count == 1 && budget == maxBudget)
            {
                break;
            }
            budget = budget * growth < maxBudget ? budget * growth : maxBudget;
        }
        bars.Mark(alive[0], "done");
        return (alive[0], spent, trained);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("rejected", "Eliminated");
        t.Legend("done", "Winner");
        t.Legend("target", "Best at the full budget");
        List<double> finals = [];
        List<double> speeds = [];
        foreach (JsonElement config in input.GetProperty("configurations").EnumerateArray())
        {
            finals.Add(config[0].GetDouble());
            speeds.Add(config[1].GetDouble());
        }
        int maxBudget = input.GetProperty("max_budget").GetInt32();
        (int winner, int spent, int[] trained) = Run(finals, speeds, input.GetProperty("noise").GetDouble(),
            input.GetProperty("keep_percent").GetInt32(), input.GetProperty("min_budget").GetInt32(),
            input.GetProperty("growth").GetInt32(), maxBudget, new Prng(input.GetProperty("seed").GetUInt64()), t);

        // What nobody running the search gets to see: every configuration trained to the end, without noise.
        double[] truth = new double[finals.Count];
        for (int config = 0; config < finals.Count; config++)
        {
            truth[config] = LearningCurve(finals[config], speeds[config], maxBudget);
        }
        int best = 0;
        for (int config = 1; config < truth.Length; config++)
        {
            if (truth[config] > truth[best])
            {
                best = config;
            }
        }
        TracedArray reveal = t.Array("score at the full budget", truth.Select(Rounded));
        reveal.Mark(best, "target");
        reveal.Mark(winner, "done");
        int full = finals.Count * maxBudget;
        if (winner == best)
        {
            t.Note($"Configuration {winner} won and is also the best at the full budget. "
                + $"The search spent {spent} epochs; training all {finals.Count} fully takes {full}");
        }
        else
        {
            t.Note($"Configuration {winner} won with {Rounded(truth[winner])} at the full budget, but configuration "
                + $"{best} would have reached {Rounded(truth[best])}: it was eliminated after {trained[best]} of "
                + $"{maxBudget} epochs. "
                + $"The search spent {spent} epochs; training all {finals.Count} fully takes {full}");
        }
    }
}

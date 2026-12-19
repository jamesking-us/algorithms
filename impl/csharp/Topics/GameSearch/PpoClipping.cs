// PPO's clipped objective on a three-armed bandit. A policy (a softmax over one preference per arm) collects a
// batch of pulls; each pull's advantage is its reward minus the batch's average. Then several epochs of gradient
// ascent reuse that one batch. Every step weighs a pull by the probability ratio new policy / old policy, which
// starts at 1 and drifts as the policy changes. Without clipping nothing stops the drift: a lucky batch can push
// the policy onto one arm so hard that it never tries the others again. The clipped objective takes the smaller
// of ratio * advantage and clip(ratio, 1 - epsilon, 1 + epsilon) * advantage, so once a pull's ratio has left
// the band in the direction its advantage favours, that pull stops pushing.
//
// The bandit's rewards are scripted (a mean per arm plus Gaussian noise from the shared generator); the policy,
// the ratios and the updates are the real computation.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

public static class PpoClipping
{
    private const int Mean = 0, Taken = 1, Advantage = 2, Old = 3, New = 4, Ratio = 5; // the batch table's columns

    /// <summary>Probabilities proportional to exp(preference). The largest is subtracted first so exp cannot overflow.</summary>
    public static double[] Softmax(double[] preferences)
    {
        double top = preferences[0];
        foreach (double value in preferences)
        {
            if (value > top)
            {
                top = value;
            }
        }
        double[] weights = preferences.Select(value => Fmath.Exp(value - top)).ToArray();
        double total = 0.0;
        foreach (double weight in weights)
        {
            total += weight;
        }
        return weights.Select(weight => weight / total).ToArray();
    }

    /// <summary>The arm whose slice of [0, 1) contains u, the slices being as wide as the probabilities.</summary>
    public static int Sample(double[] probabilities, double u)
    {
        double edge = 0.0;
        for (int arm = 0; arm < probabilities.Length - 1; arm++)
        {
            edge += probabilities[arm];
            if (u < edge)
            {
                return arm;
            }
        }
        return probabilities.Length - 1;
    }

    /// <summary>The number to two decimal places without trailing zeros, written the same way in every language.</summary>
    public static string Decimal(double value)
    {
        long hundredths = (long)(Math.Abs(value) * 100.0 + 0.5);
        string text = (hundredths / 100).ToString();
        if (hundredths % 100 != 0)
        {
            text += "." + (hundredths % 100 / 10);
            if (hundredths % 10 != 0)
            {
                text += hundredths % 10;
            }
        }
        return value < 0.0 && hundredths > 0 ? "-" + text : text;
    }

    /// <summary>The average reward the policy would earn: known here because the bandit is scripted.</summary>
    public static double ExpectedReturn(double[] policy, double[] means)
    {
        double total = 0.0;
        for (int arm = 0; arm < policy.Length; arm++)
        {
            total += policy[arm] * means[arm];
        }
        return total;
    }

    /// <summary>One training run. A null epsilon means the plain, unclipped surrogate objective.</summary>
    private sealed class Learner(double[] means, double noise, double? epsilon, double rate, Prng prng)
    {
        public double[] Preference { get; } = new double[means.Length];

        /// <summary>Pull <paramref name="size"/> arms from the current policy. Returns the arms and their advantages.</summary>
        public (List<int> Arms, List<double> Advantages) Collect(int size)
        {
            double[] policy = Softmax(Preference);
            var arms = new List<int>();
            var rewards = new List<double>();
            for (int i = 0; i < size; i++)
            {
                int arm = Sample(policy, prng.NextDouble());
                arms.Add(arm);
                rewards.Add(means[arm] + noise * prng.NextGaussian());
            }
            double average = 0.0;
            foreach (double reward in rewards)
            {
                average += reward;
            }
            average /= size;
            return (arms, rewards.Select(reward => reward - average).ToList());
        }

        /// <summary>One step of gradient ascent on the surrogate objective over the whole batch.</summary>
        public void Epoch(List<int> arms, List<double> advantages, double[] old)
        {
            double[] policy = Softmax(Preference);
            double[] gradient = new double[policy.Length];
            for (int i = 0; i < arms.Count; i++)
            {
                int arm = arms[i];
                double advantage = advantages[i];
                double ratio = policy[arm] / old[arm];
                if (epsilon is double e)
                {
                    if (advantage > 0.0 && ratio > 1.0 + e)
                    {
                        continue; // clipped: this pull has pushed its arm up enough
                    }
                    if (advantage < 0.0 && ratio < 1.0 - e)
                    {
                        continue; // clipped: this pull has pushed its arm down enough
                    }
                }
                // d(ratio)/d preference(k) = ratio * (1 if k is the arm pulled, else 0, minus policy[k])
                for (int k = 0; k < policy.Length; k++)
                {
                    gradient[k] += advantage * ratio * ((k == arm ? 1.0 : 0.0) - policy[k]);
                }
            }
            for (int k = 0; k < policy.Length; k++)
            {
                Preference[k] += rate * gradient[k] / arms.Count;
            }
        }
    }

    /// <summary>The arm the policy pulls most often; the first of them if several tie.</summary>
    public static int MostLikely(double[] policy)
    {
        int top = 0;
        for (int arm = 0; arm < policy.Length; arm++)
        {
            if (policy[arm] > policy[top])
            {
                top = arm;
            }
        }
        return top;
    }

    private static double? EpsilonOf(JsonElement run) =>
        run.GetProperty("epsilon").ValueKind == JsonValueKind.Null ? null : run.GetProperty("epsilon").GetDouble();

    /// <summary>A whole training run, untraced. Returns the final policy.</summary>
    private static double[] Train(double[] means, double noise, double? epsilon, double rate, ulong seed, int iterations,
        int batch, int epochs)
    {
        var learner = new Learner(means, noise, epsilon, rate, new Prng(seed));
        for (int i = 0; i < iterations; i++)
        {
            double[] old = Softmax(learner.Preference);
            (List<int> arms, List<double> advantages) = learner.Collect(batch);
            for (int e = 0; e < epochs; e++)
            {
                learner.Epoch(arms, advantages, old);
            }
        }
        return Softmax(learner.Preference);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("rejected", "Outside the clip band");
        List<JsonElement> armsInput = input.GetProperty("arms").EnumerateArray().ToList();
        List<string> names = armsInput.Select(a => a.GetProperty("name").GetString()!).ToList();
        double[] means = armsInput.Select(a => a.GetProperty("mean").GetDouble()).ToArray();
        List<JsonElement> runs = input.GetProperty("runs").EnumerateArray().ToList();
        List<string> runNames = runs.Select(r => r.GetProperty("name").GetString()!).ToList();
        int iterations = input.GetProperty("iterations").GetInt32();
        int batch = input.GetProperty("batch").GetInt32();
        int epochs = input.GetProperty("epochs").GetInt32();
        double noise = input.GetProperty("noise").GetDouble();
        double rate = input.GetProperty("rate").GetDouble();
        ulong seed = input.GetProperty("seed").GetUInt64();
        int best = 0;
        for (int arm = 0; arm < means.Length; arm++)
        {
            if (means[arm] > means[best])
            {
                best = arm;
            }
        }
        TracedPlot returns = t.Plot("return", runNames, "iteration", "expected reward");
        returns.Reference("best arm", means[best]);
        double? epsilon = EpsilonOf(runs[0]); // the first run is shown in detail
        TracedPlot ratios = t.Plot("ratio", names, "iteration", "new / old probability", logY: true);
        if (epsilon is double band)
        {
            ratios.Reference("1 + epsilon", 1.0 + band);
            if (band < 1.0) // a ratio cannot fall below 0, so a wider band has no lower edge
            {
                ratios.Reference("1 - epsilon", 1.0 - band);
            }
        }
        TracedGrid table = t.Table("batch", names, ["mean", "pulls", "advantage", "old", "new", "ratio"]);
        for (int arm = 0; arm < means.Length; arm++)
        {
            table.SetReal(arm, Mean, means[arm]);
        }
        List<Learner> learners = runs.Select(r => new Learner(means, noise, EpsilonOf(r), rate, new Prng(seed))).ToList();
        for (int r = 0; r < runs.Count; r++)
        {
            returns.Add(runNames[r], 0, ExpectedReturn(Softmax(learners[r].Preference), means));
        }
        for (int iteration = 1; iteration <= iterations; iteration++)
        {
            t.Set("iteration", iteration);
            for (int r = 0; r < runs.Count; r++)
            {
                Learner learner = learners[r];
                double[] old = Softmax(learner.Preference);
                (List<int> arms, List<double> advantages) = learner.Collect(batch);
                for (int e = 0; e < epochs; e++)
                {
                    learner.Epoch(arms, advantages, old);
                }
                double[] policy = Softmax(learner.Preference);
                if (r == 0)
                {
                    for (int arm = 0; arm < names.Count; arm++)
                    {
                        int pulls = 0;
                        double total = 0.0;
                        for (int i = 0; i < arms.Count; i++)
                        {
                            if (arms[i] == arm)
                            {
                                pulls++;
                                total += advantages[i];
                            }
                        }
                        double ratio = policy[arm] / old[arm];
                        table.Set(arm, Taken, pulls);
                        if (pulls > 0)
                        {
                            table.SetReal(arm, Advantage, total / pulls);
                        }
                        else
                        {
                            table.SetText(arm, Advantage, "-");
                        }
                        table.SetReal(arm, Old, old[arm]);
                        table.SetReal(arm, New, policy[arm]);
                        table.SetReal(arm, Ratio, ratio);
                        bool outside = epsilon is double eps && (ratio > 1.0 + eps || ratio < 1.0 - eps);
                        table.Mark(arm, Ratio, outside ? "rejected" : "idle");
                        ratios.Add(names[arm], iteration, ratio);
                    }
                }
                returns.Add(runNames[r], iteration, ExpectedReturn(policy, means));
            }
        }
        for (int r = 0; r < runs.Count; r++)
        {
            double[] policy = Softmax(learners[r].Preference);
            int top = MostLikely(policy);
            t.Note($"{runNames[r]}: expected reward {Decimal(ExpectedReturn(policy, means))} of a possible "
                + $"{Decimal(means[best])}; the policy pulls {names[top]} {(int)(policy[top] * 100.0 + 0.5)}% of the time");
        }
        int trials = input.GetProperty("trials").GetInt32();
        var summary = new List<string>();
        for (int r = 0; r < runs.Count; r++)
        {
            int locked = 0;
            double earned = 0.0;
            for (int trial = 1; trial <= trials; trial++)
            {
                double[] policy = Train(means, noise, EpsilonOf(runs[r]), rate, (ulong)trial, iterations, batch, epochs);
                int top = MostLikely(policy);
                if (top != best && policy[top] >= 0.9)
                {
                    locked++;
                }
                earned += ExpectedReturn(policy, means);
            }
            summary.Add($"{runNames[r]} ends locked onto a worse arm in {locked} and earns {Decimal(earned / trials)} on average");
        }
        t.Note($"Trained again with seeds 1 to {trials}: {string.Join("; ", summary)}");
    }
}

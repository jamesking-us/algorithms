// Learning from preferences. A labeller is shown two answers at a time and says which is better. A reward
// model gives every answer a score r and is fitted by gradient ascent on the Bradley-Terry likelihood, in which
// answer w beats answer l with probability sigmoid(r_w - r_l). Direct preference optimisation (DPO) skips the
// reward model: it moves a policy, here a softmax over the same answers, so that the preferred answer of each
// pair gains probability relative to a frozen reference policy; beta sets how far from the reference it may go.
//
// The labeller is scripted: each answer has a hidden quality, and a comparison prefers the answer whose quality
// (plus, for a biased labeller, a bonus per word of length) is higher after Gaussian noise from the shared
// generator. The fitting and the DPO updates are the real computations, on five answers.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class PreferenceLearning
{
    private const int Quality = 0, Length = 1, Reward = 2, Reference = 3; // then one policy column per beta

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

    /// <summary>Probabilities proportional to exp(logit). The largest is subtracted first so exp cannot overflow.</summary>
    public static double[] Softmax(double[] logits)
    {
        double top = logits[0];
        foreach (double value in logits)
        {
            if (value > top)
            {
                top = value;
            }
        }
        double[] weights = logits.Select(value => Fmath.Exp(value - top)).ToArray();
        double total = 0.0;
        foreach (double weight in weights)
        {
            total += weight;
        }
        return weights.Select(weight => weight / total).ToArray();
    }

    /// <summary>The answers from the highest score to the lowest; equal scores keep their order.</summary>
    public static List<int> OrderBy(double[] scores)
    {
        var order = new List<int>();
        for (int i = 0; i < scores.Length; i++)
        {
            int k = order.Count;
            while (k > 0 && scores[order[k - 1]] < scores[i])
            {
                k--;
            }
            order.Insert(k, i);
        }
        return order;
    }

    /// <summary>The scripted labeller: pick two different answers and return (preferred, other).</summary>
    public static (int Winner, int Loser) Label(Prng prng, double[] quality, int[] length, double noise, double lengthBias)
    {
        int n = quality.Length;
        int i = prng.NextInt(n);
        int j = prng.NextInt(n - 1);
        if (j >= i)
        {
            j++;
        }
        double gap = (quality[i] + lengthBias * length[i]) - (quality[j] + lengthBias * length[j]);
        gap += noise * prng.NextGaussian();
        return gap > 0.0 ? (i, j) : (j, i);
    }

    /// <summary>Gradient ascent on the mean log-likelihood of the preferences under the Bradley-Terry model.</summary>
    public static double[] FitRewards(List<(int Winner, int Loser)> pairs, int n, int epochs, double rate, TracedPlot chart,
        List<string> names, int every)
    {
        double[] reward = new double[n];
        for (int epoch = 1; epoch <= epochs; epoch++)
        {
            double[] gradient = new double[n];
            foreach ((int winner, int loser) in pairs)
            {
                double push = 1.0 - Fmath.Sigmoid(reward[winner] - reward[loser]); // how surprised the model still is
                gradient[winner] += push;
                gradient[loser] -= push;
            }
            for (int k = 0; k < n; k++)
            {
                reward[k] += rate * gradient[k] / pairs.Count;
            }
            if (epoch % every == 0 || epoch == 1)
            {
                for (int k = 0; k < n; k++)
                {
                    chart.Add(names[k], epoch, reward[k]);
                }
            }
        }
        return reward;
    }

    /// <summary>
    /// DPO on a softmax policy over the answers, starting from the reference. For a pair (w, l) the margin is
    /// beta times how much more the policy favours w over l than the reference does; the loss is -log sigmoid(margin).
    /// The table shows the policy after epochs 1, 2, 4, 8 and so on: a small beta needs many more epochs.
    /// </summary>
    public static double[] TrainDpo(List<(int Winner, int Loser)> pairs, double[] reference, double beta, int epochs, double rate,
        TracedGrid table, int column)
    {
        int n = reference.Length;
        double[] logits = (double[])reference.Clone();
        int shown = 1; // the next epoch after which the table is brought up to date
        for (int epoch = 1; epoch <= epochs; epoch++)
        {
            double[] gradient = new double[n];
            foreach ((int winner, int loser) in pairs)
            {
                double margin = beta * ((logits[winner] - logits[loser]) - (reference[winner] - reference[loser]));
                double push = beta * (1.0 - Fmath.Sigmoid(margin));
                gradient[winner] += push;
                gradient[loser] -= push;
            }
            for (int k = 0; k < n; k++)
            {
                logits[k] += rate * gradient[k] / pairs.Count;
            }
            if (epoch == shown || epoch == epochs)
            {
                double[] policy = Softmax(logits);
                for (int k = 0; k < n; k++)
                {
                    table.SetReal(k, column, policy[k]);
                }
                shown *= 2;
            }
        }
        return Softmax(logits);
    }

    /// <summary>A probability as a whole number of percent, rounded to the nearest.</summary>
    public static int Percent(double p) => (int)(p * 100.0 + 0.5);

    private static string Ranking(List<int> order, List<string> names) => string.Join(" > ", order.Select(k => names[k]));

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Ranked as truly");
        t.Legend("rejected", "Ranked out of place");
        List<JsonElement> answers = input.GetProperty("answers").EnumerateArray().ToList();
        int n = answers.Count;
        List<string> names = answers.Select(a => a.GetProperty("name").GetString()!).ToList();
        double[] quality = answers.Select(a => a.GetProperty("quality").GetDouble()).ToArray();
        int[] length = answers.Select(a => a.GetProperty("length").GetInt32()).ToArray();
        double[] betas = input.GetProperty("betas").EnumerateArray().Select(x => x.GetDouble()).ToArray();
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        TracedGrid wins = t.Table("wins", names, names);
        List<string> columns = ["quality", "length", "reward", "reference", .. betas.Select(b => "policy beta=" + Decimal(b))];
        TracedGrid table = t.Table("answers",
            answers.Select(a => a.GetProperty("name").GetString() + ": " + a.GetProperty("text").GetString()).ToList(), columns);
        double[] reference = input.GetProperty("reference").EnumerateArray().Select(x => x.GetDouble()).ToArray();
        double[] start = Softmax(reference);
        for (int k = 0; k < n; k++)
        {
            table.SetReal(k, Quality, quality[k]);
            table.Set(k, Length, length[k]);
            table.SetReal(k, Reference, start[k]);
        }
        int[,] counts = new int[n, n];
        var pairs = new List<(int Winner, int Loser)>();
        int comparisons = input.GetProperty("comparisons").GetInt32();
        for (int c = 0; c < comparisons; c++)
        {
            (int winner, int loser) = Label(prng, quality, length, input.GetProperty("noise").GetDouble(),
                input.GetProperty("length_bias").GetDouble());
            pairs.Add((winner, loser));
            counts[winner, loser]++;
            wins.Set(winner, loser, counts[winner, loser]);
        }
        TracedPlot chart = t.Plot("reward model", names, "epoch", "reward");
        int every = input.GetProperty("show_every").GetInt32();
        double[] reward = FitRewards(pairs, n, input.GetProperty("epochs").GetInt32(), input.GetProperty("rate").GetDouble(),
            chart, names, every);
        List<int> learned = OrderBy(reward);
        List<int> truth = OrderBy(quality);
        for (int place = 0; place < n; place++)
        {
            table.SetReal(learned[place], Reward, reward[learned[place]]);
            table.Mark(learned[place], Reward, learned[place] == truth[place] ? "done" : "rejected");
        }
        string verdict = learned.SequenceEqual(truth) ? "the same order" : "a different order";
        t.Note($"Rewards rank the answers {Ranking(learned, names)}; their hidden quality ranks them "
            + $"{Ranking(truth, names)}: {verdict}");
        for (int b = 0; b < betas.Length; b++)
        {
            double beta = betas[b];
            double[] policy = TrainDpo(pairs, reference, beta, input.GetProperty("dpo_epochs").GetInt32(),
                input.GetProperty("dpo_rate").GetDouble(), table, Reference + 1 + b);
            // The policy DPO aims at, if the reward model is right: the reference reweighted by exp(reward / beta).
            double[] target = Softmax(Enumerable.Range(0, n).Select(k => reference[k] + reward[k] / beta).ToArray());
            int top = OrderBy(policy)[0];
            t.Note($"DPO with beta = {Decimal(beta)}: the policy gives {names[top]} {Percent(policy[top])}% "
                + $"(the reference gave {Percent(start[top])}%). Reweighting the reference by exp(reward / beta) "
                + $"predicts {Percent(target[top])}%");
        }
    }
}

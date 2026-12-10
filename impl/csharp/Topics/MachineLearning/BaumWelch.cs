// Baum-Welch: learn the probabilities of a hidden Markov model from a sequence of observations alone.
//
// Each round is one step of expectation-maximisation. The forward table holds alpha[s][t], the probability of
// the first t + 1 observations ending in state s; the backward table holds beta[s][t], the probability of the
// rest given state s at step t. Their product, divided by the probability of the whole sequence, is how likely
// state s was at step t. Adding these up gives expected counts: how often each state started the sequence,
// moved to each state, and showed each symbol. Dividing the counts by their totals gives the new model. The
// probability of the observations can only go up from one round to the next.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class BaumWelch
{
    /// <summary>start[s], transition[r][s] and emission[s][o], kept in one table: one row per state.</summary>
    public sealed class Model(TracedGrid table, int states, int symbols)
    {
        public TracedGrid Table { get; } = table;
        public int N { get; } = states;
        public int M { get; } = symbols;

        public double Start(int s) => Table.RealValue(s, 0);

        public double Transition(int r, int s) => Table.RealValue(r, 1 + s);

        public double Emission(int s, int o) => Table.RealValue(s, 1 + N + o);
    }

    /// <summary>alpha[s][t] = P(o_0 .. o_t, state s at t). Returns P(all observations).</summary>
    public static double Forward(Model model, TracedGrid alpha, int[] observations)
    {
        for (int s = 0; s < model.N; s++)
        {
            alpha.SetReal(s, 0, model.Start(s) * model.Emission(s, observations[0]));
        }
        for (int t = 1; t < observations.Length; t++)
        {
            for (int s = 0; s < model.N; s++)
            {
                double total = 0.0;
                for (int r = 0; r < model.N; r++)
                {
                    total += alpha.RealValue(r, t - 1) * model.Transition(r, s);
                }
                alpha.SetReal(s, t, total * model.Emission(s, observations[t]));
            }
        }
        double likelihood = 0.0;
        for (int s = 0; s < model.N; s++)
        {
            likelihood += alpha.RealValue(s, observations.Length - 1);
        }
        return likelihood;
    }

    /// <summary>beta[s][t] = P(o_t+1 .. o_T-1 | state s at t).</summary>
    public static void Backward(Model model, TracedGrid beta, int[] observations)
    {
        int last = observations.Length - 1;
        for (int s = 0; s < model.N; s++)
        {
            beta.SetReal(s, last, 1.0);
        }
        for (int t = last - 1; t >= 0; t--)
        {
            for (int s = 0; s < model.N; s++)
            {
                double total = 0.0;
                for (int r = 0; r < model.N; r++)
                {
                    total += model.Transition(s, r) * model.Emission(r, observations[t + 1]) * beta.RealValue(r, t + 1);
                }
                beta.SetReal(s, t, total);
            }
        }
    }

    /// <summary>Fill the counts table, laid out like the model: expected starts, moves and emissions of each state.</summary>
    public static void ExpectedCounts(Model model, TracedGrid alpha, TracedGrid beta, TracedGrid counts, int[] observations, double likelihood)
    {
        int n = model.N;
        for (int s = 0; s < n; s++)
        {
            counts.SetReal(s, 0, alpha.RealValue(s, 0) * beta.RealValue(s, 0) / likelihood);
        }
        for (int r = 0; r < n; r++)
        {
            for (int s = 0; s < n; s++)
            {
                double total = 0.0; // expected number of moves r -> s: the sum over t of xi_t(r, s)
                for (int t = 0; t < observations.Length - 1; t++)
                {
                    total += alpha.RealValue(r, t) * model.Transition(r, s) * model.Emission(s, observations[t + 1])
                        * beta.RealValue(s, t + 1);
                }
                counts.SetReal(r, 1 + s, total / likelihood);
            }
        }
        for (int s = 0; s < n; s++)
        {
            for (int o = 0; o < model.M; o++)
            {
                double total = 0.0; // expected number of times state s shows symbol o: the sum of gamma_t(s) where o_t = o
                for (int t = 0; t < observations.Length; t++)
                {
                    if (observations[t] == o)
                    {
                        total += alpha.RealValue(s, t) * beta.RealValue(s, t);
                    }
                }
                counts.SetReal(s, 1 + n + o, total / likelihood);
            }
        }
    }

    /// <summary>Each part of each row of the model becomes the matching counts divided by their total.</summary>
    public static void ReEstimate(Model model, TracedGrid counts)
    {
        int n = model.N;
        double starts = 0.0;
        for (int s = 0; s < n; s++)
        {
            starts += counts.RealValue(s, 0);
        }
        for (int s = 0; s < n; s++)
        {
            model.Table.SetReal(s, 0, counts.RealValue(s, 0) / starts);
        }
        foreach ((int lo, int hi) in new[] { (1, 1 + n), (1 + n, 1 + n + model.M) })
        {
            for (int s = 0; s < n; s++)
            {
                double total = 0.0;
                for (int c = lo; c < hi; c++)
                {
                    total += counts.RealValue(s, c);
                }
                if (total == 0.0)
                {
                    continue; // the state is never visited: keep its old probabilities
                }
                for (int c = lo; c < hi; c++)
                {
                    model.Table.SetReal(s, c, counts.RealValue(s, c) / total);
                }
            }
        }
    }

    /// <summary>Run the rounds; show the first <paramref name="shown"/> in full and only the log-likelihood of the others.</summary>
    public static double Train(Model model, TracedGrid alpha, TracedGrid beta, TracedGrid counts, TracedPlot chart, Tracer t,
        int[] observations, int rounds, int shown)
    {
        double logLikelihood;
        for (int round = 1; round <= rounds; round++)
        {
            if (round > shown)
            {
                t.Pause();
            }
            double likelihood = Forward(model, alpha, observations);
            logLikelihood = Fmath.Log(likelihood);
            t.Resume();
            chart.Add("log-likelihood", round - 1, logLikelihood);
            t.Set("log-likelihood", logLikelihood);
            if (round > shown)
            {
                t.Pause();
            }
            Backward(model, beta, observations);
            ExpectedCounts(model, alpha, beta, counts, observations, likelihood);
            ReEstimate(model, counts);
            t.Resume();
            t.Set("round", round);
            if (round == shown && rounds > shown)
            {
                t.Note("Skipping ahead: from here on only the log-likelihood is shown");
            }
        }
        for (int r = 0; r < model.N; r++) // the model as it ends up, after the rounds that were not shown
        {
            for (int c = 0; c < model.Table.Cols; c++)
            {
                model.Table.SetReal(r, c, model.Table.RealValue(r, c));
            }
        }
        logLikelihood = Fmath.Log(Forward(model, alpha, observations));
        chart.Add("log-likelihood", rounds, logLikelihood);
        t.Set("log-likelihood", logLikelihood);
        return logLikelihood;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        string[] states = input.GetProperty("states").EnumerateArray().Select(s => s.GetString()!).ToArray();
        string[] symbols = input.GetProperty("symbols").EnumerateArray().Select(s => s.GetString()!).ToArray();
        int[] observations = input.GetProperty("observations").EnumerateArray().Select(o => o.GetInt32()).ToArray();
        int n = states.Length;
        string[] rows = Enumerable.Range(0, n).Select(s => states[s]).ToArray();
        string[] columns = new[] { "start" }.Concat(states.Select(s => $"to {s[0]}")).Concat(symbols.Select(o => $"shows {o}")).ToArray();
        var values = new List<double[]>();
        for (int s = 0; s < n; s++)
        {
            IEnumerable<double> row = new[] { input.GetProperty("start")[s].GetDouble() }
                .Concat(input.GetProperty("transition")[s].EnumerateArray().Select(p => p.GetDouble()))
                .Concat(input.GetProperty("emission")[s].EnumerateArray().Select(p => p.GetDouble()));
            values.Add(row.ToArray());
        }
        t.Set("observations", string.Join(" ", observations.Select(o => symbols[o])));
        TracedGrid table = t.Grid("model", JsonSerializer.SerializeToElement(new { values, row_labels = rows, col_labels = columns }));
        string[] steps = observations.Select(o => symbols[o][..1]).ToArray();
        TracedGrid alpha = t.Table("forward", rows, steps);
        TracedGrid beta = t.Table("backward", rows, steps);
        TracedGrid counts = t.Table("expected counts", rows, columns);
        TracedPlot chart = t.Plot("training", ["log-likelihood"], "round", "log P(observations)");
        Train(new Model(table, n, symbols.Length), alpha, beta, counts, chart, t, observations,
            input.GetProperty("rounds").GetInt32(), input.GetProperty("shown").GetInt32());
    }
}

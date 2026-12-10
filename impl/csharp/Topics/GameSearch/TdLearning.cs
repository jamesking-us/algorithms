// TD(0) prediction on a random walk: a walker starts in the middle of a chain and steps left or
// right at random until it falls off an end, earning 1 at the right end and 0 at the left. After
// every step the estimate of the state it left moves towards the reward plus the estimate of the
// state it reached: the target is bootstrapped from the estimates themselves.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

/// <summary>
/// Estimates of every state's value, one set per learning rate, all learning from the same walks.
/// Node 0 of the chain is the left end, nodes 1 to n the states, node n + 1 the right end.
/// </summary>
public sealed class TdLearning
{
    private readonly TracedGraph _chain;
    private readonly double[] _rates;
    private readonly Prng _prng;
    private readonly Tracer _t;
    private readonly int _n;
    private readonly string[] _columns;
    private readonly TracedGrid _table;
    private readonly TracedPlot _chart;
    private readonly double[][] _value;

    /// <summary>A learning rate as at most two decimals, e.g. 0.1 or 0.05.</summary>
    public static string RateLabel(double rate)
    {
        int hundredths = (int)(rate * 100.0 + 0.5);
        int whole = hundredths / 100, fraction = hundredths % 100;
        return fraction % 10 == 0 ? $"{whole}.{fraction / 10}" : $"{whole}.{fraction:D2}";
    }

    public TdLearning(TracedGraph chain, double[] rates, Prng prng, Tracer t)
    {
        _chain = chain;
        _rates = rates;
        _prng = prng;
        _t = t;
        _n = chain.Size - 2;
        var labels = Enumerable.Range(1, _n).Select(chain.Label).ToList();
        _columns = rates.Select(rate => $"α = {RateLabel(rate)}").ToArray();
        _table = t.Table("values", labels, ["true", .. _columns]);
        _chart = t.Plot("error", _columns, "episode", "mean error");
        // Every estimate starts at 0.5; the ends are worth nothing once reached.
        _value = new double[rates.Length][];
        for (int k = 0; k < rates.Length; k++)
        {
            _value[k] = new double[_n + 2];
            for (int s = 1; s <= _n; s++)
            {
                _value[k][s] = 0.5;
            }
        }
        for (int s = 1; s <= _n; s++)
        {
            _table.SetReal(s - 1, 0, TrueValue(s));
            for (int k = 0; k < rates.Length; k++)
            {
                _table.SetReal(s - 1, k + 1, _value[k][s]);
            }
            chain.SetValue(s, _value[0][s]);
        }
        chain.LabelEdge(_n, _n + 1, "+1");
    }

    /// <summary>The chance of leaving by the right end from state s: s / (n + 1).</summary>
    private double TrueValue(int s) => (double)s / (_n + 1);

    /// <summary>The mean distance of the estimates for rate k from the true values.</summary>
    private double Error(int k)
    {
        double total = 0.0;
        for (int s = 1; s <= _n; s++)
        {
            total += Math.Abs(_value[k][s] - TrueValue(s));
        }
        return total / _n;
    }

    /// <summary>Walk from the middle to an end, updating after every step. Returns the steps taken.</summary>
    public int Episode()
    {
        int s = (_n + 1) / 2;
        _chain.MarkNode(s, "active");
        int steps = 0;
        while (0 < s && s <= _n)
        {
            int step = _prng.NextInt(2);
            int after = step == 0 ? s - 1 : s + 1;
            _chain.MarkNode(s, "idle");
            _chain.MarkNode(after, "active");
            double reward = after == _n + 1 ? 1.0 : 0.0;
            for (int k = 0; k < _rates.Length; k++)
            {
                double[] v = _value[k];
                double target = reward + v[after]; // bootstrapped: the reward plus the estimate of where the walk went
                double delta = target - v[s];
                _t.Set($"TD error, {_columns[k]}", delta);
                v[s] += _rates[k] * delta;
                _table.SetReal(s - 1, k + 1, v[s]);
            }
            _chain.SetValue(s, _value[0][s]);
            s = after;
            steps++;
        }
        _chain.MarkNode(s, "idle");
        for (int k = 0; k < _rates.Length; k++)
        {
            _t.Set($"TD error, {_columns[k]}", null);
        }
        return steps;
    }

    /// <summary>Run the episodes. The first <paramref name="shown"/> are recorded step by step, the
    /// rest only every <paramref name="every"/> episodes, by what they changed.</summary>
    public void Learn(int episodes, int shown, int every)
    {
        double[][] onScreen = Copy();
        for (int episode = 1; episode <= episodes; episode++)
        {
            if (episode <= shown)
            {
                _t.Set("episode", episode);
                Episode();
                PlotErrors(episode);
                if (episode == 1)
                {
                    FirstLesson();
                }
                if (episode == shown && shown < episodes)
                {
                    _t.Note($"From here on the trace skips ahead, showing the estimates every {every} episodes");
                    onScreen = Copy();
                    _t.Pause(); // the episodes run on, but their steps are not recorded
                }
            }
            else
            {
                Episode();
                if (episode % every == 0 || episode == episodes)
                {
                    _t.Resume();
                    _t.Set("episode", episode);
                    ShowChanges(onScreen);
                    PlotErrors(episode);
                    onScreen = Copy();
                    _t.Pause();
                }
            }
        }
        _t.Resume();
    }

    private double[][] Copy() => _value.Select(v => (double[])v.Clone()).ToArray();

    /// <summary>After the first episode, say which estimates moved, if only one did.</summary>
    private void FirstLesson()
    {
        var changed = Enumerable.Range(1, _n).Where(s => _value[0][s] != 0.5).ToList();
        if (changed.Count == 1)
        {
            _t.Note($"Only {_chain.Label(changed[0])} changed: with every estimate at 0.5 and no reward on the way, "
                + "the TD error is 0 until the walk reaches an end");
        }
    }

    private void PlotErrors(int episode)
    {
        for (int k = 0; k < _rates.Length; k++)
        {
            _chart.Add(_columns[k], episode, Error(k));
        }
    }

    /// <summary>Bring the table and the chain up to date, given the estimates they showed last.</summary>
    private void ShowChanges(double[][] onScreen)
    {
        for (int s = 1; s <= _n; s++)
        {
            for (int k = 0; k < _rates.Length; k++)
            {
                if (_value[k][s] != onScreen[k][s])
                {
                    _table.SetReal(s - 1, k + 1, _value[k][s]);
                }
            }
            if (_value[0][s] != onScreen[0][s])
            {
                _chain.SetValue(s, _value[0][s]);
            }
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Walker");
        TracedGraph chain = t.Graph("chain", input.GetProperty("chain"));
        double[] rates = input.GetProperty("rates").EnumerateArray().Select(e => e.GetDouble()).ToArray();
        var walk = new TdLearning(chain, rates, new Prng(input.GetProperty("seed").GetUInt64()), t);
        walk.Learn(input.GetProperty("episodes").GetInt32(), input.GetProperty("shown").GetInt32(),
            input.GetProperty("every").GetInt32());
    }
}

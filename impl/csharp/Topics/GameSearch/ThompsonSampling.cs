// Thompson sampling: run an A/B test by keeping a Beta distribution over each variant's unknown success
// rate, drawing one sample from each, showing the next visitor the variant whose draw is highest, and
// updating that variant's distribution with what the visitor did.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

public static class ThompsonSampling
{
    private static readonly string[] States = ["target", "frontier", "path", "visited"]; // variants A, B, C, D
    private const int Samples = 40; // each curve is drawn through Samples + 1 points

    /// <summary>
    /// A sample from Beta(wins + 1, losses + 1), the belief about a rate after that many wins and losses.
    /// A sum of k exponential waits is a Gamma(k) sample, and X / (X + Y) for X ~ Gamma(a) and Y ~ Gamma(b) is
    /// a Beta(a, b) sample. An exponential wait is -log of a uniform number. This works for whole-number
    /// parameters, which is all a count of wins and losses can give.
    /// </summary>
    public static double BetaDraw(int wins, int losses, Prng prng)
    {
        double x = 0.0;
        for (int k = 0; k < wins + 1; k++)
        {
            x -= Fmath.Log(1.0 - prng.NextDouble());
        }
        double y = 0.0;
        for (int k = 0; k < losses + 1; k++)
        {
            y -= Fmath.Log(1.0 - prng.NextDouble());
        }
        return x / (x + y);
    }

    /// <summary>
    /// The density of Beta(wins + 1, losses + 1) at a rate: proportional to rate^wins * (1 - rate)^losses,
    /// scaled by (wins + losses + 1)! / (wins! losses!). Computed through logarithms so nothing overflows.
    /// </summary>
    public static double BetaDensity(int wins, int losses, double rate)
    {
        if (rate <= 0.0)
        {
            return wins == 0 ? losses + 1 : 0.0;
        }
        if (rate >= 1.0)
        {
            return losses == 0 ? wins + 1 : 0.0;
        }
        double logDensity = Fmath.Log(wins + losses + 1);
        for (int k = 1; k <= wins; k++) // the binomial coefficient, one factor at a time
        {
            logDensity += Fmath.Log(losses + k) - Fmath.Log(k);
        }
        logDensity += wins * Fmath.Log(rate) + losses * Fmath.Log(1.0 - rate);
        return Fmath.Exp(logDensity);
    }

    /// <summary>The belief about one variant as a line across the plane, scaled so that its peak is at height 1.</summary>
    public static List<(double X, double Y)> Curve(int wins, int losses)
    {
        double[] heights = new double[Samples + 1];
        double peak = 0.0;
        for (int k = 0; k <= Samples; k++)
        {
            heights[k] = BetaDensity(wins, losses, (double)k / Samples);
            if (heights[k] > peak)
            {
                peak = heights[k];
            }
        }
        var points = new List<(double X, double Y)>();
        for (int k = 0; k <= Samples; k++)
        {
            points.Add(((double)k / Samples, heights[k] / peak));
        }
        return points;
    }

    /// <summary>A rate as a whole number of percent, rounded to the nearest.</summary>
    private static int Percent(double rate) => (int)(rate * 100.0 + 0.5);

    /// <summary>A non-negative number to one decimal place.</summary>
    private static string OnePlace(double value)
    {
        int tenths = (int)(value * 10.0 + 0.5);
        return $"{tenths / 10}.{tenths % 10}";
    }

    private static string Letter(int variant) => ((char)('A' + variant)).ToString();

    /// <summary>Variants of a page with unknown success rates, and what has been seen of each so far.</summary>
    private sealed class Experiment
    {
        private readonly IReadOnlyList<double> _rates;
        private readonly string _strategy;
        private readonly Prng _prng;
        private readonly TracedPlane _plane;
        private readonly int[] _wins;
        private readonly int[] _losses;
        private int _shown; // visitors so far
        private readonly TracedArray _traffic;
        private readonly List<int> _markers = []; // one point per variant, moved to each draw
        private readonly double[] _draws; // the latest draw for each variant
        private int _winner; // the variant whose latest draw was highest

        public Experiment(IReadOnlyList<double> rates, string strategy, Prng prng, TracedPlane plane, Tracer t)
        {
            _rates = rates;
            _strategy = strategy;
            _prng = prng;
            _plane = plane;
            _wins = new int[rates.Count];
            _losses = new int[rates.Count];
            _traffic = t.Array("traffic", new int[rates.Count]);
            _draws = new double[rates.Count];
            Array.Fill(_draws, 0.5);
            for (int variant = 0; variant < rates.Count; variant++)
            {
                string name = Letter(variant);
                t.Legend(States[variant], $"Variant {name}");
                _traffic.Pointer(name, variant);
                // The true rate, which the algorithm never sees. Each variant's dot sits a little higher.
                int truth = plane.Add(rates[variant], 1.1 + 0.1 * variant,
                    $"{name} is really {Percent(rates[variant])}%");
                plane.Mark(truth, States[variant]);
                plane.Path(name, Curve(0, 0), false, States[variant]);
                if (strategy == "thompson")
                {
                    int marker = plane.Add(0.5, 0.0, name, "diamond");
                    plane.Mark(marker, States[variant]);
                    _markers.Add(marker);
                }
            }
        }

        public int VisitorsOf(int variant) => _wins[variant] + _losses[variant];

        /// <summary>
        /// Thompson sampling draws a rate for every variant from its belief and takes the highest draw.
        /// The even split takes the variants in turn.
        /// </summary>
        private int Choose()
        {
            if (_strategy == "split")
            {
                return _shown % _rates.Count;
            }
            _winner = 0;
            for (int variant = 0; variant < _rates.Count; variant++)
            {
                _draws[variant] = BetaDraw(_wins[variant], _losses[variant], _prng);
                _plane.Move(_markers[variant], _draws[variant], 0.0);
                if (_draws[variant] > _draws[_winner])
                {
                    _winner = variant;
                }
            }
            _plane.Probe(_markers[_winner]);
            return _winner;
        }

        /// <summary>Choose a variant, show it to one visitor and update the belief about it. Returns the variant.</summary>
        public int ShowVisitor()
        {
            int variant = Choose();
            bool converted = _prng.NextDouble() < _rates[variant];
            _shown++;
            if (converted)
            {
                _wins[variant]++;
            }
            else
            {
                _losses[variant]++;
            }
            _traffic.Set(variant, _wins[variant] + _losses[variant]);
            _plane.Path(Letter(variant), Curve(_wins[variant], _losses[variant]), false, States[variant]);
            return variant;
        }

        /// <summary>Bring the latest draws, the bars and the curves up to date, given the traffic the bars showed last.</summary>
        public void Redraw(int[] drawn)
        {
            if (_strategy == "thompson")
            {
                for (int variant = 0; variant < _rates.Count; variant++)
                {
                    _plane.Move(_markers[variant], _draws[variant], 0.0);
                }
                _plane.Probe(_markers[_winner]);
            }
            for (int variant = 0; variant < _rates.Count; variant++)
            {
                int visitors = _wins[variant] + _losses[variant];
                if (visitors != drawn[variant])
                {
                    drawn[variant] = visitors;
                    _traffic.Set(variant, visitors);
                    _plane.Path(Letter(variant), Curve(_wins[variant], _losses[variant]), false, States[variant]);
                }
            }
        }
    }

    /// <summary>
    /// Show the page to `visitors` people. The first few are traced one by one; after that the picture is
    /// brought up to date every `reportEvery` visitors. Regret is the conversions lost, in expectation,
    /// against showing everyone the best variant. Returns how many visitors each variant got.
    /// </summary>
    public static int[] RunTest(IReadOnlyList<double> rates, string strategy, int visitors, int shownOneByOne,
        int reportEvery, ulong seed, TracedPlane plane, Tracer t)
    {
        var experiment = new Experiment(rates, strategy, new Prng(seed), plane, t);
        string name = strategy == "split" ? "even split" : "Thompson sampling";
        string[] series = strategy == "split" ? ["even split"] : [name, "even split"];
        TracedPlot chart = t.Plot("regret", series, "visitors", "conversions lost");
        int best = 0;
        for (int variant = 1; variant < rates.Count; variant++)
        {
            if (rates[variant] > rates[best])
            {
                best = variant;
            }
        }
        double regret = 0.0;
        double splitRegret = 0.0; // what taking the variants in turn would have lost by now
        int[] drawn = new int[rates.Count];
        if (shownOneByOne == 0)
        {
            t.Pause();
        }
        for (int visitor = 1; visitor <= visitors; visitor++)
        {
            if (visitor <= shownOneByOne)
            {
                t.Set("visitor", visitor);
            }
            int variant = experiment.ShowVisitor();
            regret += rates[best] - rates[variant];
            splitRegret += rates[best] - rates[(visitor - 1) % rates.Count];
            t.Resume(); // if it was paused: what follows is recorded
            if (visitor == shownOneByOne && visitor < visitors)
            {
                t.Note("Later visitors are handled the same way. From here on the picture is brought up to date "
                    + $"every {reportEvery} visitors");
                for (int other = 0; other < rates.Count; other++)
                {
                    drawn[other] = experiment.VisitorsOf(other);
                }
            }
            if (visitor % reportEvery == 0 || visitor == visitors)
            {
                if (visitor > shownOneByOne)
                {
                    t.Set("visitor", visitor);
                    experiment.Redraw(drawn);
                }
                chart.Add(name, visitor, regret);
                if (strategy != "split")
                {
                    chart.Add("even split", visitor, splitRegret);
                }
            }
            if (visitor >= shownOneByOne && visitor < visitors)
            {
                t.Pause(); // the next visitor is handled, but not recorded step by step
            }
        }
        int share = Percent((double)experiment.VisitorsOf(best) / visitors);
        t.Note($"{name}: the best variant, {Letter(best)}, was shown to {share}% of the {visitors} "
            + $"visitors. Conversions lost to the other variants, in expectation: {OnePlace(regret)}");
        int[] traffic = new int[rates.Count];
        for (int variant = 0; variant < rates.Count; variant++)
        {
            traffic[variant] = experiment.VisitorsOf(variant);
        }
        return traffic;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("beliefs", input.GetProperty("plane"));
        List<double> rates = input.GetProperty("rates").EnumerateArray().Select(rate => rate.GetDouble()).ToList();
        RunTest(rates, input.GetProperty("strategy").GetString()!, input.GetProperty("visitors").GetInt32(),
            input.GetProperty("shown").GetInt32(), input.GetProperty("report_every").GetInt32(),
            input.GetProperty("seed").GetUInt64(), plane, t);
    }
}

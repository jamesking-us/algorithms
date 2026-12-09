// Multi-armed bandits: share pulls between slot machines so as to win often while still finding the best one.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

/// <summary>Arms that pay 1 with a fixed chance each, unknown to the player, and 0 otherwise.</summary>
public sealed class MultiArmedBandit
{
    // The columns of the table.
    private const int Rate = 0;
    private const int PullsColumn = 1;
    private const int WinsColumn = 2;
    private const int EstimateColumn = 3;
    private const int BoundColumn = 4;

    private readonly double[] _rates;
    private readonly string _strategy;
    private readonly double _epsilon;
    private readonly Prng _prng;
    private readonly Tracer _t;
    private readonly TracedGrid _table;
    private int _total; // pulls so far, over all arms

    public int[] Pulls { get; }
    public int[] Wins { get; }
    public double[] Estimate { get; }
    public double[] Bound { get; }

    public MultiArmedBandit(double[] rates, string strategy, double epsilon, Prng prng, Tracer t)
    {
        _rates = rates;
        _strategy = strategy;
        _epsilon = epsilon;
        _prng = prng;
        _t = t;
        Pulls = new int[rates.Length];
        Wins = new int[rates.Length];
        Estimate = new double[rates.Length];
        Bound = new double[rates.Length];
        var columns = new List<string> { "true rate", "pulls", "wins", "estimate" };
        if (strategy == "ucb1")
        {
            columns.Add("bound");
        }
        _table = t.Table("arms", Enumerable.Range(0, rates.Length).Select(ArmName).ToList(), columns);
        for (int arm = 0; arm < rates.Length; arm++)
        {
            _table.SetReal(arm, Rate, rates[arm]);
        }
    }

    private static string ArmName(int arm) => ((char)('A' + arm)).ToString();

    /// <summary>
    /// The square root by Newton's iteration, written out so that every language computes the same digits.
    /// In your own code, call the library's sqrt.
    /// </summary>
    public static double SquareRoot(double value)
    {
        if (value <= 0.0)
        {
            return 0.0;
        }
        double root = (value + 1.0) / 2.0; // never below the true root
        for (int i = 0; i < 40; i++)
        {
            root = (root + value / root) / 2.0;
        }
        return root;
    }

    /// <summary>The arm with the highest estimate, the first of them if several are equal.</summary>
    private int BestEstimate()
    {
        int best = 0;
        for (int arm = 1; arm < _rates.Length; arm++)
        {
            if (Estimate[arm] > Estimate[best])
            {
                best = arm;
            }
        }
        return best;
    }

    /// <summary>Usually the arm that has paid best so far; with chance epsilon, any arm at random.</summary>
    private int ChooseEpsilonGreedy()
    {
        if (_prng.NextDouble() < _epsilon)
        {
            _t.Note("A random arm this time, to explore");
            return _prng.NextInt(_rates.Length);
        }
        return BestEstimate();
    }

    /// <summary>
    /// Every arm once; then the arm whose estimate plus uncertainty bonus is highest.
    /// The bonus sqrt(2 ln n / pulls) is large for an arm that has been tried rarely, and it
    /// shrinks as the arm is tried, so no arm is given up on for good.
    /// </summary>
    private int ChooseUcb1()
    {
        for (int arm = 0; arm < _rates.Length; arm++)
        {
            if (Pulls[arm] == 0)
            {
                return arm;
            }
        }
        int best = 0;
        for (int arm = 0; arm < _rates.Length; arm++)
        {
            double bonus = SquareRoot(2.0 * Fmath.Log(_total) / Pulls[arm]);
            Bound[arm] = Estimate[arm] + bonus;
            _table.SetReal(arm, BoundColumn, Bound[arm]);
            if (Bound[arm] > Bound[best])
            {
                best = arm;
            }
        }
        return best;
    }

    /// <summary>Choose an arm, pull it and learn from what it paid. Returns the arm.</summary>
    public int Pull()
    {
        int arm = _strategy == "ucb1" ? ChooseUcb1() : ChooseEpsilonGreedy();
        _table.Mark(arm, EstimateColumn, "active");
        bool won = _prng.NextDouble() < _rates[arm];
        _total++;
        Pulls[arm]++;
        _table.Set(arm, PullsColumn, Pulls[arm]);
        if (won)
        {
            Wins[arm]++;
            _table.Set(arm, WinsColumn, Wins[arm]);
        }
        Estimate[arm] = (double)Wins[arm] / Pulls[arm];
        _table.SetReal(arm, EstimateColumn, Estimate[arm]);
        _table.Mark(arm, EstimateColumn, "idle");
        return arm;
    }

    /// <summary>Bring the table up to date, given what it showed last.</summary>
    public void Show(int[] shownPulls, int[] shownWins, double[] shownBound)
    {
        for (int arm = 0; arm < _rates.Length; arm++)
        {
            if (Pulls[arm] != shownPulls[arm])
            {
                _table.Set(arm, PullsColumn, Pulls[arm]);
                _table.SetReal(arm, EstimateColumn, Estimate[arm]);
            }
            if (Wins[arm] != shownWins[arm])
            {
                _table.Set(arm, WinsColumn, Wins[arm]);
            }
            if (_strategy == "ucb1" && Bound[arm] != shownBound[arm])
            {
                _table.SetReal(arm, BoundColumn, Bound[arm]);
            }
        }
    }

    /// <summary>The regret to one decimal place.</summary>
    private static string RegretText(double regret)
    {
        int tenths = (int)(regret * 10.0 + 0.5);
        return $"{tenths / 10}.{tenths % 10}";
    }

    /// <summary>
    /// Pull `pulls` times. The first `shown` pulls are shown one by one, then the table is brought up to
    /// date after 25, 50, 100 pulls and so on, and the regret is plotted every ten pulls.
    /// Regret is what was lost against always pulling the best arm: the best rate minus the rate of
    /// the arm pulled, added up. Returns how often each arm was pulled.
    /// </summary>
    public static int[] Play(double[] rates, string strategy, double epsilon, int pulls, int shown, ulong seed, Tracer t)
    {
        var bandit = new MultiArmedBandit(rates, strategy, epsilon, new Prng(seed), t);
        TracedPlot chart = t.Plot("regret", ["regret"], "pulls", "regret");
        int best = 0;
        for (int arm = 1; arm < rates.Length; arm++)
        {
            if (rates[arm] > rates[best])
            {
                best = arm;
            }
        }
        double regret = 0.0;
        int nextReport = 25;
        int[] shownPulls = (int[])bandit.Pulls.Clone();
        int[] shownWins = (int[])bandit.Wins.Clone();
        double[] shownBound = (double[])bandit.Bound.Clone();
        if (shown == 0)
        {
            t.Pause();
        }
        for (int n = 1; n <= pulls; n++)
        {
            int arm = bandit.Pull();
            regret += rates[best] - rates[arm];
            if (n <= shown)
            {
                t.Set("pulls", n);
            }
            t.Resume(); // if it was paused: what follows is recorded
            if (n % 10 == 0)
            {
                chart.Add("regret", n, regret);
            }
            if (n > shown && (n >= nextReport || n == pulls))
            {
                t.Set("pulls", n);
                bandit.Show(shownPulls, shownWins, shownBound);
                shownPulls = (int[])bandit.Pulls.Clone();
                shownWins = (int[])bandit.Wins.Clone();
                shownBound = (double[])bandit.Bound.Clone();
                while (nextReport <= n)
                {
                    nextReport = 2 * nextReport;
                }
            }
            if (n == shown)
            {
                t.Note("From here on the table is brought up to date after 25, 50, 100 pulls and so on");
                shownPulls = (int[])bandit.Pulls.Clone();
                shownWins = (int[])bandit.Wins.Clone();
                shownBound = (double[])bandit.Bound.Clone();
            }
            if (n >= shown)
            {
                t.Pause(); // the next pull runs, but is not recorded step by step
            }
        }
        t.Resume();
        t.Note($"After {pulls} pulls the best arm, {ArmName(best)}, had {bandit.Pulls[best]} of them. "
            + $"Expected winnings lost to the other arms: {RegretText(regret)}");
        return bandit.Pulls;
    }

    public static void Run(JsonElement input, Tracer t) =>
        Play(input.GetProperty("arms").EnumerateArray().Select(rate => rate.GetDouble()).ToArray(),
            input.GetProperty("strategy").GetString()!, input.GetProperty("epsilon").GetDouble(),
            input.GetProperty("pulls").GetInt32(), input.GetProperty("shown_pulls").GetInt32(),
            (ulong)input.GetProperty("seed").GetInt64(), t);
}

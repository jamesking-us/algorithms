// Regret matching: two players learn a zero-sum game by playing it repeatedly against each other.
//
// After each round a player asks, for every action: how much better would I have done had I played that instead?
// These regrets are added up. The next strategy plays each action in proportion to its positive total regret (and
// uniformly when no regret is positive). The strategy of the moment keeps chasing the other player and cycles, but the
// average of the strategies played converges to a Nash equilibrium. Against a fixed opponent it finds the best reply.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

public static class RegretMatching
{
    /// <summary>A player's cumulative regrets and the sum of the strategies it has played.</summary>
    public sealed class Learner(int actions)
    {
        public int[] Regrets { get; } = new int[actions];
        public double[] StrategySum { get; } = new double[actions];

        private int Positive()
        {
            int total = 0;
            foreach (int r in Regrets)
            {
                if (r > 0)
                {
                    total += r;
                }
            }
            return total;
        }

        /// <summary>Each action in proportion to its positive regret; uniform when no regret is positive.</summary>
        public double[] Strategy()
        {
            int total = Positive();
            if (total == 0)
            {
                return Enumerable.Repeat(1.0 / Regrets.Length, Regrets.Length).ToArray();
            }
            return Regrets.Select(r => (double)(r > 0 ? r : 0) / total).ToArray();
        }

        /// <summary>Draw an action from the current strategy, in whole numbers: a ticket for each unit of positive
        /// regret.</summary>
        public int Choose(Prng prng)
        {
            int total = Positive();
            if (total == 0)
            {
                return prng.NextInt(Regrets.Length);
            }
            int ticket = prng.NextInt(total);
            for (int a = 0; a < Regrets.Length; a++)
            {
                if (Regrets[a] > 0)
                {
                    if (ticket < Regrets[a])
                    {
                        return a;
                    }
                    ticket -= Regrets[a];
                }
            }
            return Regrets.Length - 1;
        }

        public double[] Average(int rounds) => StrategySum.Select(s => s / rounds).ToArray();
    }

    /// <summary>An action drawn with probability proportional to its weight.</summary>
    public static int FixedChoice(Prng prng, int[] weights)
    {
        int total = weights.Sum();
        int ticket = prng.NextInt(total);
        for (int a = 0; a < weights.Length; a++)
        {
            if (ticket < weights[a])
            {
                return a;
            }
            ticket -= weights[a];
        }
        return weights.Length - 1;
    }

    /// <summary>The first player's fully mixed equilibrium strategy, if there is one: the x with x·A equal in every
    /// column (the second player is then indifferent) and summing to 1. Solved by Gaussian elimination; an empty
    /// list if the system is singular or the answer has a negative entry.</summary>
    public static double[] Equilibrium(int[][] payoff)
    {
        int n = payoff.Length;
        var rows = new double[n + 1][];
        for (int j = 0; j < n; j++)
        {
            rows[j] = [.. Enumerable.Range(0, n).Select(i => (double)payoff[i][j]), -1.0, 0.0];
        }
        rows[n] = [.. Enumerable.Repeat(1.0, n), 0.0, 1.0];
        int size = n + 1;
        for (int col = 0; col < size; col++)
        {
            int pivot = col;
            for (int r = col + 1; r < size; r++)
            {
                if (Math.Abs(rows[r][col]) > Math.Abs(rows[pivot][col]))
                {
                    pivot = r;
                }
            }
            if (Math.Abs(rows[pivot][col]) < 1e-12)
            {
                return [];
            }
            (rows[col], rows[pivot]) = (rows[pivot], rows[col]);
            for (int r = 0; r < size; r++)
            {
                if (r == col)
                {
                    continue;
                }
                double factor = rows[r][col] / rows[col][col];
                for (int c = col; c <= size; c++)
                {
                    rows[r][c] -= factor * rows[col][c];
                }
            }
        }
        double[] x = Enumerable.Range(0, n).Select(i => rows[i][size] / rows[i][i]).ToArray();
        return x.Any(p => p < -1e-9) ? [] : x;
    }

    public static int Percent(double p) => (int)(p * 100.0 + 0.5);

    private static string MixText(List<string> names, double[] mix) =>
        string.Join(", ", Enumerable.Range(0, names.Count).Select(a => $"{names[a]} {Percent(mix[a])}%"));

    /// <summary>What is on screen: each learner's regrets, the strategies table and the first player's average
    /// strategy.</summary>
    private sealed class Board
    {
        private readonly Tracer _t;
        private readonly List<string> _names;
        private readonly List<TracedArray> _bars = [];

        public TracedGrid Table { get; }
        public TracedPlot Chart { get; }

        public Board(Tracer t, List<string> names, int learners)
        {
            _t = t;
            _names = names;
            for (int p = 0; p < learners; p++)
            {
                _bars.Add(t.LabelledArray($"player {p + 1} regrets", new int[names.Count], names));
            }
            Table = t.Table("strategies", ["P1 now", "P1 average", "P2 now", "P2 average"], names);
            Chart = t.Plot("player 1 strategy", [.. names.Select(n => $"{n} average"), $"{names[0]} now"], "round",
                "probability", yMin: 0, yMax: 1);
        }

        public void Show(List<Learner> players, double[] fixedMix, int rounds)
        {
            _t.Set("round", rounds);
            for (int p = 0; p < _bars.Count; p++)
            {
                for (int a = 0; a < _names.Count; a++)
                {
                    _bars[p].Set(a, players[p].Regrets[a]);
                }
            }
            for (int p = 0; p < 2; p++)
            {
                double[] now = p < players.Count ? players[p].Strategy() : fixedMix;
                double[] average = p < players.Count ? players[p].Average(rounds) : fixedMix;
                for (int a = 0; a < _names.Count; a++)
                {
                    Table.Set(2 * p, a, Percent(now[a]));
                    Table.Set(2 * p + 1, a, Percent(average[a]));
                }
            }
            Plot(players, rounds);
        }

        /// <summary>Add player 1's average strategy and its current chance of rock to the chart.</summary>
        public void Plot(List<Learner> players, int rounds)
        {
            double[] average = players[0].Average(rounds);
            for (int a = 0; a < _names.Count; a++)
            {
                Chart.Add($"{_names[a]} average", rounds, average[a]);
            }
            Chart.Add($"{_names[0]} now", rounds, players[0].Strategy()[0]);
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        List<string> names = input.GetProperty("actions").EnumerateArray().Select(name => name.GetString()!).ToList();
        // payoff[a][b]: what player 1 wins when it plays a and player 2 plays b
        int[][] payoff = input.GetProperty("payoff").EnumerateArray()
            .Select(row => row.EnumerateArray().Select(v => v.GetInt32()).ToArray()).ToArray();
        int n = names.Count;
        JsonElement opponent = input.GetProperty("opponent");
        bool learns = opponent.ValueKind == JsonValueKind.Null; // otherwise player 2 plays a fixed mix
        int learners = learns ? 2 : 1;
        int[] weights = [];
        double[] fixedMix = [];
        if (!learns)
        {
            weights = opponent.EnumerateArray().Select(v => v.GetInt32()).ToArray();
            int total = weights.Sum();
            fixedMix = weights.Select(w => (double)w / total).ToArray();
        }
        var players = Enumerable.Range(0, learners).Select(_ => new Learner(n)).ToList();
        var board = new Board(t, names, learners);
        t.Legend("done", "Best reply");
        t.Legend("target", "Played this round");

        if (learns)
        {
            double[] target = Equilibrium(payoff);
            bool same = true;
            for (int a = 1; a < target.Length; a++)
            {
                if (Math.Abs(target[a] - target[0]) > 1e-9)
                {
                    same = false;
                }
            }
            if (target.Length > 0 && same)
            {
                board.Chart.Reference("equilibrium, every action", target[0]);
            }
            else
            {
                for (int a = 0; a < target.Length; a++)
                {
                    board.Chart.Reference($"{names[a]} at equilibrium", target[a]);
                }
            }
            t.Note("Both players start with no regrets and play uniformly at random");
        }
        else
        {
            t.Note($"Player 2 does not learn: it always plays {MixText(names, fixedMix)}");
        }

        int rounds = input.GetProperty("rounds").GetInt32();
        int detail = input.GetProperty("detail").GetInt32();
        int every = input.GetProperty("every").GetInt32();
        int boardEvery = input.GetProperty("board_every").GetInt32();
        for (int r = 1; r <= rounds; r++)
        {
            List<double[]> strategies = players.Select(player => player.Strategy()).ToList();
            int first = players[0].Choose(prng);
            int second = learns ? players[1].Choose(prng) : FixedChoice(prng, weights);
            // Regret of each action: what it would have won against what the other player did, minus what was won.
            for (int a = 0; a < n; a++)
            {
                players[0].Regrets[a] += payoff[a][second] - payoff[first][second];
            }
            if (learns)
            {
                for (int b = 0; b < n; b++)
                {
                    players[1].Regrets[b] += payoff[first][second] - payoff[first][b];
                }
            }
            for (int p = 0; p < learners; p++)
            {
                for (int a = 0; a < n; a++)
                {
                    players[p].StrategySum[a] += strategies[p][a];
                }
            }
            if (r <= detail)
            {
                t.Note($"Round {r}: player 1 plays {names[first]}, player 2 plays {names[second]}; player 1 wins {payoff[first][second]}");
                board.Table.Mark(0, first, "target");
                board.Table.Mark(2, second, "target");
                board.Show(players, fixedMix, r);
                board.Table.Mark(0, first, "idle");
                board.Table.Mark(2, second, "idle");
            }
            else if (r % boardEvery == 0 || r == rounds)
            {
                board.Show(players, fixedMix, r);
            }
            else if (r % every == 0)
            {
                board.Plot(players, r);
            }
            if (r == detail)
            {
                t.Note($"From here on the chart gets a point every {every} rounds, and the regrets and table are shown every {boardEvery}");
            }
        }

        double[] mean = players[0].Average(rounds);
        if (!learns)
        {
            int best = 0;
            double bestValue = 0.0;
            for (int a = 0; a < n; a++)
            {
                double value = 0.0;
                for (int b = 0; b < n; b++)
                {
                    value += fixedMix[b] * payoff[a][b];
                }
                if (a == 0 || value > bestValue)
                {
                    best = a;
                    bestValue = value;
                }
            }
            board.Table.Mark(1, best, "done");
            t.Note($"Against this fixed mix the best reply is {names[best]}; regret matching plays it {Percent(mean[best])}% of the time on average, and the regrets of the other actions keep falling");
        }
        else
        {
            string shares = MixText(names, mean);
            double[] balance = Equilibrium(payoff);
            int gap = 0;
            for (int a = 0; a < balance.Length; a++)
            {
                int off = Percent(mean[a]) - Percent(balance[a]);
                gap = Math.Max(gap, off >= 0 ? off : -off);
            }
            if (balance.Length > 0 && gap <= 5)
            {
                t.Note($"After {rounds} rounds player 1's average strategy is {shares}; the equilibrium is {MixText(names, balance)}. The strategy of the moment still swings from one action to another");
            }
            else
            {
                t.Note($"After {rounds} rounds player 1's average strategy is {shares}; the strategy of the moment still swings from one action to another");
            }
        }
    }
}

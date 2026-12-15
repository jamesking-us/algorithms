// Elo ratings from pairwise comparisons: every model starts with the same rating. Before a comparison
// the ratings give an expected score for each side, from a logistic curve of the rating difference; after
// it, each rating moves by K times (actual score minus expected score). A surprising win moves the ratings
// a lot, an expected one hardly at all.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class EloRating
{
    private const double Start = 1500.0; // everyone's first rating
    private const double Ln10 = 2.302585092994046;
    private const int Rating = 0, Wins = 1, Losses = 2; // the columns of the table

    /// <summary>The chance the ratings give to the first side: 1 / (1 + 10^((opponent - rating) / 400)).</summary>
    public static double ExpectedScore(double rating, double opponent) =>
        1.0 / (1.0 + Fmath.Exp((opponent - rating) / 400.0 * Ln10));

    /// <summary>A stand-in for a judge comparing two answers: pick two models at random and let the first
    /// win with the chance its hidden strength gives it. Return (winner, loser) pairs.</summary>
    public static List<(int Winner, int Loser)> DrawnGames(IReadOnlyList<int> strengths, int count, Prng prng)
    {
        var games = new List<(int Winner, int Loser)>();
        for (int game = 0; game < count; game++)
        {
            int first = prng.NextInt(strengths.Count);
            int second = prng.NextInt(strengths.Count - 1);
            if (second >= first)
            {
                second++;
            }
            double chance = ExpectedScore(strengths[first], strengths[second]);
            if (prng.NextDouble() < chance)
            {
                games.Add((first, second));
            }
            else
            {
                games.Add((second, first));
            }
        }
        return games;
    }

    /// <summary>Update the ratings after each (winner, loser) game in turn and return the final ratings.</summary>
    public static double[] Rate(IReadOnlyList<string> names, IReadOnlyList<(int Winner, int Loser)> games, double k,
        TracedGrid table, TracedPlot chart, Tracer t)
    {
        var ratings = Enumerable.Repeat(Start, names.Count).ToArray();
        for (int model = 0; model < names.Count; model++)
        {
            table.SetReal(model, Rating, Start);
            table.Set(model, Wins, 0);
            table.Set(model, Losses, 0);
            chart.Add(names[model], 0, Start);
        }
        double biggest = 0.0; // the largest single change so far
        for (int game = 0; game < games.Count; game++)
        {
            var (winner, loser) = games[game];
            t.Set("game", $"{game + 1}: {names[winner]} beats {names[loser]}");
            double winnerRating = table.GetReal(winner, Rating);
            double loserRating = table.GetReal(loser, Rating);
            double expected = ExpectedScore(winnerRating, loserRating);
            double change = k * (1.0 - expected); // the loser's change is k * (0 - (1 - expected)): the same size
            if (expected < 0.4 && change > biggest)
            {
                biggest = change;
                t.Note($"Upset: the ratings gave {names[winner]} a {(int)(expected * 100.0 + 0.5)}% chance against "
                    + $"{names[loser]}, so {(int)(change + 0.5)} points change hands");
            }
            ratings[winner] = winnerRating + change;
            ratings[loser] = loserRating - change;
            table.SetReal(winner, Rating, ratings[winner]);
            table.Set(winner, Wins, table.Value(winner, Wins) + 1);
            table.SetReal(loser, Rating, ratings[loser]);
            table.Set(loser, Losses, table.Value(loser, Losses) + 1);
            chart.Add(names[winner], game + 1, ratings[winner]);
            chart.Add(names[loser], game + 1, ratings[loser]);
        }
        for (int model = 0; model < names.Count; model++)
        {
            chart.Add(names[model], games.Count, ratings[model]); // carry every line to the right edge
        }
        return ratings;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Leader");
        var names = input.GetProperty("models").EnumerateArray().Select(n => n.GetString()!).ToList();
        List<(int Winner, int Loser)> games;
        if (input.TryGetProperty("games", out JsonElement given))
        {
            games = given.EnumerateArray().Select(g => (g[0].GetInt32(), g[1].GetInt32())).ToList();
        }
        else
        {
            var strengths = input.GetProperty("strengths").EnumerateArray().Select(s => s.GetInt32()).ToList();
            games = DrawnGames(strengths, input.GetProperty("rounds").GetInt32(),
                new Prng(input.GetProperty("seed").GetUInt64()));
        }
        TracedGrid table = t.Table("ratings", names, ["rating", "wins", "losses"]);
        TracedPlot chart = t.Plot("rating after each game", names, "game", "rating");
        int k = input.GetProperty("k").GetInt32();
        t.Set("K", k);
        double[] ratings = Rate(names, games, k, table, chart, t);
        int best = 0;
        for (int model = 1; model < names.Count; model++)
        {
            if (ratings[model] > ratings[best])
            {
                best = model;
            }
        }
        table.Mark(best, Rating, "done");
        t.Note($"After {games.Count} games {names[best]} leads with a rating of {(int)(ratings[best] + 0.5)}");
    }
}

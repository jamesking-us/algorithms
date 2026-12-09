// Schelling's segregation model: mild preferences of individuals add up to a sharply divided town.
//
// Agents of two groups live on a grid with some empty cells. An agent is content if at least a given share of its
// occupied neighbours (the up to eight cells around it) belong to its own group, and an agent with no neighbours is
// content. In every round each agent that is not content moves to an empty cell chosen at random. Rounds go on until
// everyone is content or the rounds run out. Even agents who would happily be in a minority end up in large
// single-group neighbourhoods.
using System.Text.Json;
using Algoviz;

namespace Topics.Simulation;

public static class SchellingSegregation
{
    private const int Empty = 0;
    private static readonly (int Dr, int Dc)[] Around =
        [(-1, -1), (-1, 0), (-1, 1), (0, -1), (0, 1), (1, -1), (1, 0), (1, 1)];

    /// <summary>The mark of each group.</summary>
    private static string State(int group) => group == 1 ? "visited" : "active";

    /// <summary>How many of the occupied cells around (r, c) hold the same group as (r, c), and how many are occupied.</summary>
    private static (int Same, int Occupied) Neighbours(int[,] town, int r, int c)
    {
        int n = town.GetLength(0);
        int same = 0, occupied = 0;
        foreach (var (dr, dc) in Around)
        {
            int nr = r + dr, nc = c + dc;
            if (nr >= 0 && nr < n && nc >= 0 && nc < n && town[nr, nc] != Empty)
            {
                occupied++;
                if (town[nr, nc] == town[r, c]) same++;
            }
        }
        return (same, occupied);
    }

    /// <summary>At least <paramref name="similar"/> percent of the agent's neighbours are like it (in whole numbers: no rounding).</summary>
    private static bool Content(int[,] town, int r, int c, int similar)
    {
        var (same, occupied) = Neighbours(town, r, c);
        return same * 100 >= similar * occupied;
    }

    /// <summary>The percentage of all agents' neighbours that belong to the agent's own group.</summary>
    private static double Similarity(int[,] town)
    {
        int n = town.GetLength(0);
        int sameTotal = 0, occupiedTotal = 0;
        for (int r = 0; r < n; r++)
        {
            for (int c = 0; c < n; c++)
            {
                if (town[r, c] != Empty)
                {
                    var (same, occupied) = Neighbours(town, r, c);
                    sameTotal += same;
                    occupiedTotal += occupied;
                }
            }
        }
        return occupiedTotal > 0 ? 100.0 * sameTotal / occupiedTotal : 100.0;
    }

    /// <summary>
    /// Visit the agents in reading order, as they stood when the round began; move each one that is not content to a
    /// random empty cell. Returns the number of moves.
    /// </summary>
    public static int OneRound(TracedGrid grid, int[,] town, int similar, Prng prng)
    {
        int n = town.GetLength(0);
        var agents = new List<(int R, int C)>();
        for (int r = 0; r < n; r++)
        {
            for (int c = 0; c < n; c++)
            {
                if (town[r, c] != Empty) agents.Add((r, c));
            }
        }
        int moves = 0;
        foreach (var (r, c) in agents)
        {
            if (Content(town, r, c, similar)) continue;
            var empties = new List<(int R, int C)>();
            for (int er = 0; er < n; er++)
            {
                for (int ec = 0; ec < n; ec++)
                {
                    if (town[er, ec] == Empty) empties.Add((er, ec));
                }
            }
            var (toR, toC) = empties[prng.NextInt(empties.Count)];
            int group = town[r, c];
            grid.Mark(r, c, "target");
            town[toR, toC] = group;
            town[r, c] = Empty;
            grid.Mark(r, c, "idle");
            grid.Mark(toR, toC, State(group));
            moves++;
        }
        return moves;
    }

    /// <summary>Run rounds until nobody moves or <paramref name="rounds"/> have passed. Returns the number of rounds that had moves.</summary>
    public static int Schelling(TracedGrid grid, TracedPlot chart, Tracer t, int[,] town, int similar, int rounds,
                                Prng prng)
    {
        int agents = 0;
        foreach (int cell in town)
        {
            if (cell != Empty) agents++;
        }
        chart.Add("similar neighbours", 0, Similarity(town));
        for (int number = 1; number <= rounds; number++)
        {
            t.Set("round", number);
            int moves = OneRound(grid, town, similar, prng);
            chart.Add("similar neighbours", number, Similarity(town));
            chart.Add("agents moving", number, agents > 0 ? 100.0 * moves / agents : 0.0);
            if (moves == 0)
            {
                t.Note("Every agent is content: nobody moves any more.");
                return number - 1;
            }
        }
        return rounds;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("visited", "Blue group");
        t.Legend("active", "Orange group");
        t.Legend("target", "Not content: moving");
        int n = input.GetProperty("size").GetInt32();
        int blue = input.GetProperty("blue").GetInt32();
        int orange = input.GetProperty("orange").GetInt32();
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        var cells = Enumerable.Repeat(1, blue).Concat(Enumerable.Repeat(2, orange))
            .Concat(Enumerable.Repeat(Empty, n * n - blue - orange)).ToList();
        prng.Shuffle(cells);
        var town = new int[n, n];
        for (int r = 0; r < n; r++)
        {
            for (int c = 0; c < n; c++)
            {
                town[r, c] = cells[r * n + c];
            }
        }
        TracedGrid grid = t.Grid("town", JsonSerializer.SerializeToElement(
            new { cells = Enumerable.Repeat(new string('.', n), n).ToArray() }));
        for (int r = 0; r < n; r++)
        {
            for (int c = 0; c < n; c++)
            {
                if (town[r, c] != Empty) grid.Mark(r, c, State(town[r, c]));
            }
        }
        TracedPlot chart = t.Plot("segregation", ["similar neighbours", "agents moving"], "round", "percent");
        int similar = input.GetProperty("similar").GetInt32();
        t.Set("wants alike (%)", similar);
        Schelling(grid, chart, t, town, similar, input.GetProperty("rounds").GetInt32(), prng);
    }
}

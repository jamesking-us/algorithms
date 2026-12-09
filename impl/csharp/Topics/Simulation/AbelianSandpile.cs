// Abelian sandpile: drop grains one at a time; a cell holding four or more topples, one grain to each neighbour.
//
// A toppling can push neighbours to four in turn, so one grain may set off an avalanche. Grains
// pushed over the edge of the grid are lost, which is why every avalanche ends. The pile it settles
// into does not depend on the order in which unstable cells topple: that is what "abelian" means.
using System.Text.Json;
using Algoviz;

namespace Topics.Simulation;

public static class AbelianSandpile
{
    private static readonly string[] Shades = ["idle", "tree", "done", "frontier"]; // 0, 1, 2 and 3 grains; four or more is unstable
    private static readonly (int Dr, int Dc)[] Steps = [(-1, 0), (0, 1), (1, 0), (0, -1)];

    private static string Shade(int height) => height < 4 ? Shades[height] : "path";

    /// <summary>Write a cell's new height, coloured by how many grains it holds.</summary>
    private static void Place(TracedGrid pile, int r, int c, int height)
    {
        pile.Set(r, c, height);
        pile.Mark(r, c, Shade(height));
    }

    /// <summary>Drop one grain on (r, c) and topple until no cell holds four. Returns the topplings and the grains lost.</summary>
    public static (int Topplings, int Lost) AddGrain(TracedGrid pile, TracedQueue unstable, int r, int c)
    {
        int height = pile.Value(r, c) + 1;
        Place(pile, r, c, height);
        if (height == 4)
        {
            unstable.Push(pile.Cell(r, c));
        }
        int topplings = 0, lost = 0;
        while (!unstable.IsEmpty)
        {
            int cell = unstable.Pop();
            r = pile.Row(cell);
            c = pile.Col(cell);
            height = pile.Value(r, c) - 4;
            Place(pile, r, c, height);
            topplings++;
            foreach (var (dr, dc) in Steps)
            {
                int nr = r + dr, nc = c + dc;
                if (nr < 0 || nr >= pile.Rows || nc < 0 || nc >= pile.Cols)
                {
                    lost++; // over the edge: this grain leaves the pile
                    continue;
                }
                int grown = pile.Value(nr, nc) + 1;
                Place(pile, nr, nc, grown);
                if (grown == 4)
                {
                    unstable.Push(pile.Cell(nr, nc));
                }
            }
            if (height >= 4)
            {
                unstable.Push(cell); // it still holds four or more: it topples again later
            }
        }
        return (topplings, lost);
    }

    private static int[,] Heights(TracedGrid pile)
    {
        var heights = new int[pile.Rows, pile.Cols];
        for (int r = 0; r < pile.Rows; r++)
        {
            for (int c = 0; c < pile.Cols; c++)
            {
                heights[r, c] = pile.Value(r, c);
            }
        }
        return heights;
    }

    /// <summary>
    /// Drop <paramref name="grains"/> grains, at the centre or, given a Prng, on random cells. Returns the grains lost.
    /// The first <paramref name="detailed"/> grains are shown toppling by toppling. After that the pile is shown
    /// every <paramref name="showEvery"/> grains: only the cells that changed are redrawn.
    /// </summary>
    public static int Sandpile(TracedGrid pile, TracedQueue unstable, TracedPlot chart, Tracer t, int grains, Prng? prng,
        int detailed, int showEvery)
    {
        for (int r = 0; r < pile.Rows; r++)
        {
            for (int c = 0; c < pile.Cols; c++)
            {
                if (pile.Value(r, c) > 0)
                {
                    pile.Mark(r, c, Shade(pile.Value(r, c)));
                }
            }
        }
        int[,] shown = new int[0, 0]; // what the picture shows while recording is paused
        var avalanches = new List<(int Grain, int Topplings)>(); // charted when the pile is next shown
        int lost = 0;
        for (int grain = 1; grain <= grains; grain++)
        {
            if (grain == detailed + 1)
            {
                t.Note($"Skipping ahead: from here on the pile is shown every {showEvery} grains.");
                shown = Heights(pile);
                t.Pause();
            }
            int r = pile.Rows / 2, c = pile.Cols / 2;
            if (prng is not null)
            {
                r = prng.NextInt(pile.Rows);
                c = prng.NextInt(pile.Cols);
            }
            var (topplings, fallen) = AddGrain(pile, unstable, r, c);
            lost += fallen;
            if (topplings > 0)
            {
                avalanches.Add((grain, topplings));
            }
            if (grain > detailed)
            {
                if (grain % showEvery != 0 && grain != grains)
                {
                    continue;
                }
                t.Resume();
                for (int rr = 0; rr < pile.Rows; rr++)
                {
                    for (int cc = 0; cc < pile.Cols; cc++)
                    {
                        if (pile.Value(rr, cc) != shown[rr, cc])
                        {
                            Place(pile, rr, cc, pile.Value(rr, cc));
                        }
                    }
                }
                shown = Heights(pile);
            }
            foreach (var (when, size) in avalanches)
            {
                chart.Add("topplings", when, size);
            }
            avalanches.Clear();
            t.Set("grains dropped", grain);
            t.Set("topplings", topplings);
            t.Set("grains lost", lost);
            if (grain > detailed)
            {
                t.Pause();
            }
        }
        t.Resume();
        return lost;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("tree", "1 grain");
        t.Legend("done", "2 grains");
        t.Legend("frontier", "3 grains");
        t.Legend("path", "Unstable: 4 or more");
        int n = input.GetProperty("size").GetInt32();
        Prng? prng = input.TryGetProperty("seed", out JsonElement seed) ? new Prng(seed.GetUInt64()) : null;
        bool randomStart = input.TryGetProperty("start", out JsonElement start) && start.GetString() == "random";
        var values = new int[n][];
        for (int r = 0; r < n; r++)
        {
            values[r] = new int[n];
            for (int c = 0; c < n; c++)
            {
                values[r][c] = randomStart ? prng!.NextInt(4) : 0;
            }
        }
        TracedGrid pile = t.Grid("pile", JsonSerializer.SerializeToElement(new { values }));
        TracedQueue unstable = t.Queue("unstable", of: "pile");
        TracedPlot chart = t.Plot("avalanches", ["topplings"], "grain", "topplings");
        bool randomDrops = input.GetProperty("drop").GetString() == "random";
        Sandpile(pile, unstable, chart, t, input.GetProperty("grains").GetInt32(), randomDrops ? prng : null,
            input.GetProperty("detailed").GetInt32(), input.GetProperty("show_every").GetInt32());
    }
}

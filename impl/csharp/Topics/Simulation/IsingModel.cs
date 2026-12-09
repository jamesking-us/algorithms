// The Ising model: a lattice of spins, up or down, that prefer to agree with their neighbours, shaken by heat.
//
// Each spin s is +1 or -1 and the energy is E = -(sum of s_i * s_j over neighbouring pairs), so agreeing
// neighbours lower it. The lattice wraps round at the edges. The Metropolis algorithm samples the states a magnet
// at temperature T visits: pick a random spin and work out the change dE that flipping it would make. Flip it if
// dE <= 0; otherwise flip it only with probability exp(-dE / T). Cold lattices settle into large domains that all
// point one way; hot ones stay a random mess. One sweep is as many attempts as there are spins.
using System.Text.Json;
using Algoviz;

namespace Topics.Simulation;

public static class IsingModel
{
    /// <summary>The mark of a spin: up or down.</summary>
    private static string State(int spin) => spin == 1 ? "frontier" : "visited";

    /// <summary>The sum of the four neighbouring spins; the lattice wraps round at the edges.</summary>
    private static int NeighbourSum(int[,] spins, int r, int c)
    {
        int n = spins.GetLength(0);
        return spins[(r + n - 1) % n, c] + spins[r, (c + 1) % n] + spins[(r + 1) % n, c] + spins[r, (c + n - 1) % n];
    }

    /// <summary>-(sum of s_i * s_j over neighbouring pairs), each pair counted once: to the right and below.</summary>
    private static int Energy(int[,] spins)
    {
        int n = spins.GetLength(0);
        int total = 0;
        for (int r = 0; r < n; r++)
        {
            for (int c = 0; c < n; c++)
            {
                total -= spins[r, c] * (spins[r, (c + 1) % n] + spins[(r + 1) % n, c]);
            }
        }
        return total;
    }

    /// <summary>One Metropolis step. Returns the spin tried, the energy change of flipping it and whether it flipped.</summary>
    private static (int R, int C, int Delta, bool Flip) Attempt(int[,] spins, double temperature, Prng prng)
    {
        int n = spins.GetLength(0);
        int r = prng.NextInt(n);
        int c = prng.NextInt(n);
        int delta = 2 * spins[r, c] * NeighbourSum(spins, r, c);
        bool flip = delta <= 0 || prng.NextDouble() < Fmath.Exp(-delta / temperature);
        if (flip)
        {
            spins[r, c] = -spins[r, c];
        }
        return (r, c, delta, flip);
    }

    /// <summary>
    /// Run <paramref name="sweeps"/> sweeps. The first <paramref name="detailed"/> attempts are shown one by one; after
    /// that the lattice is redrawn once at the end of every sweep.
    /// </summary>
    public static void Metropolis(TracedGrid lattice, TracedPlot chart, Tracer t, int[,] spins, double temperature,
                                  int sweeps, int detailed, Prng prng)
    {
        int n = spins.GetLength(0);
        int e = Energy(spins);
        int m = 0;
        foreach (int spin in spins)
        {
            m += spin;
        }
        var shown = (int[,])spins.Clone(); // the lattice as last drawn
        t.Set("energy", e);
        t.Set("magnetisation", m);
        chart.Add("energy", 0, (double)e / (n * n));
        chart.Add("magnetisation", 0, (double)m / (n * n));
        for (int sweep = 1; sweep <= sweeps; sweep++)
        {
            for (int k = 0; k < n * n; k++)
            {
                int step = (sweep - 1) * n * n + k;
                if (step == detailed)
                {
                    t.Note($"From here on the lattice is redrawn once per sweep of {n * n} attempts.");
                }
                if (step >= detailed)
                {
                    t.Pause();
                }
                var (r, c, delta, flip) = Attempt(spins, temperature, prng);
                lattice.Mark(r, c, "active");
                if (flip)
                {
                    e += delta;
                    m += 2 * spins[r, c];
                    t.Set("energy", e);
                }
                lattice.Mark(r, c, State(spins[r, c]));
                if (step < detailed)
                {
                    shown[r, c] = spins[r, c];
                }
            }
            t.Resume();
            for (int r = 0; r < n; r++)
            {
                for (int c = 0; c < n; c++)
                {
                    if (shown[r, c] != spins[r, c])
                    {
                        shown[r, c] = spins[r, c];
                        lattice.Mark(r, c, State(spins[r, c]));
                    }
                }
            }
            t.Set("sweep", sweep);
            t.Set("energy", e);
            t.Set("magnetisation", m);
            chart.Add("energy", sweep, (double)e / (n * n));
            chart.Add("magnetisation", sweep, (double)m / (n * n));
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Spin up");
        t.Legend("visited", "Spin down");
        t.Legend("active", "Trying to flip");
        int n = input.GetProperty("size").GetInt32();
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        var spins = new int[n, n];
        bool random = input.GetProperty("start").GetString() == "random";
        for (int r = 0; r < n; r++)
        {
            for (int c = 0; c < n; c++)
            {
                spins[r, c] = random ? 1 - 2 * prng.NextInt(2) : 1;
            }
        }
        TracedGrid lattice = t.Grid("lattice", JsonSerializer.SerializeToElement(
            new { cells = Enumerable.Repeat(new string('.', n), n).ToArray() }));
        for (int r = 0; r < n; r++)
        {
            for (int c = 0; c < n; c++)
            {
                lattice.Mark(r, c, State(spins[r, c]));
            }
        }
        TracedPlot chart = t.Plot("measurements", ["energy", "magnetisation"], "sweep", "per spin");
        double temperature = input.GetProperty("temperature").GetDouble();
        t.Set("T", temperature);
        Metropolis(lattice, chart, t, spins, temperature, input.GetProperty("sweeps").GetInt32(),
                   input.GetProperty("detailed").GetInt32(), prng);
    }
}

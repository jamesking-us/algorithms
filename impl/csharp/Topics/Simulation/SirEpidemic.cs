// The SIR epidemic model, twice: people on a grid who meet four others a day, and the differential equations.
//
// Everyone is susceptible (S), infected (I) or recovered (R). On the grid, each day every infected person meets four
// people, either the neighbours above, right, below and left or four people picked at random from the whole grid,
// infects each one who is susceptible with probability beta, and then recovers with probability gamma; all changes
// are worked out from the day before. The basic reproduction number R0 is the number of people one case infects in
// a population with no immunity: here R0 = 4 * beta / gamma, so beta = R0 * gamma / 4. The equations describe a
// well-mixed population with the same R0, as fractions of it:
// S' = -b * S * I, I' = b * S * I - gamma * I, R' = gamma * I, with b = R0 * gamma. They are integrated with RK4.
using System.Text.Json;
using Algoviz;

namespace Topics.Simulation;

public static class SirEpidemic
{
    private const int Susceptible = 0;
    private const int Infected = 1;
    private const int Recovered = 2;
    private static readonly (int Dr, int Dc)[] Steps = [(-1, 0), (0, 1), (1, 0), (0, -1)]; // above, right, below, left
    private const int Substeps = 4; // RK4 steps per day

    /// <summary>The people (r, c) meets today: its neighbours on the grid, or four people anywhere.</summary>
    private static List<(int R, int C)> Contacts(int n, int r, int c, string mixing, Prng prng)
    {
        var met = new List<(int R, int C)>();
        if (mixing == "neighbours")
        {
            foreach (var (dr, dc) in Steps)
            {
                int nr = r + dr, nc = c + dc;
                if (nr >= 0 && nr < n && nc >= 0 && nc < n) met.Add((nr, nc));
            }
            return met;
        }
        for (int k = 0; k < 4; k++)
        {
            int cell = prng.NextInt(n * n);
            met.Add((cell / n, cell % n));
        }
        return met;
    }

    /// <summary>
    /// One day on the grid. <paramref name="people"/> is the day before and is only read; returns the new day.
    /// Infected people act in reading order: each meets its contacts and infects them, then may recover.
    /// </summary>
    public static int[,] Spread(TracedGrid grid, int[,] people, string mixing, double beta, double gamma, Prng prng)
    {
        int n = people.GetLength(0);
        var after = (int[,])people.Clone();
        for (int r = 0; r < n; r++)
        {
            for (int c = 0; c < n; c++)
            {
                if (people[r, c] != Infected) continue;
                foreach (var (mr, mc) in Contacts(n, r, c, mixing, prng))
                {
                    if (after[mr, mc] == Susceptible && prng.NextDouble() < beta)
                    {
                        after[mr, mc] = Infected;
                        grid.Mark(mr, mc, "path");
                    }
                }
                if (prng.NextDouble() < gamma)
                {
                    after[r, c] = Recovered;
                    grid.Mark(r, c, "done");
                }
            }
        }
        return after;
    }

    /// <summary>(S', I', R') for the well-mixed model.</summary>
    private static (double S, double I, double R) Derivative(double s, double i, double b, double gamma)
    {
        double infections = b * s * i;
        double recoveries = gamma * i;
        return (-infections, infections - recoveries, recoveries);
    }

    /// <summary>One RK4 step of size h.</summary>
    private static (double S, double I, double R) Rk4((double S, double I, double R) y, double b, double gamma, double h)
    {
        var (s, i, r) = y;
        var (ds1, di1, dr1) = Derivative(s, i, b, gamma);
        var (ds2, di2, dr2) = Derivative(s + h / 2.0 * ds1, i + h / 2.0 * di1, b, gamma);
        var (ds3, di3, dr3) = Derivative(s + h / 2.0 * ds2, i + h / 2.0 * di2, b, gamma);
        var (ds4, di4, dr4) = Derivative(s + h * ds3, i + h * di3, b, gamma);
        return (s + h / 6.0 * (ds1 + 2.0 * ds2 + 2.0 * ds3 + ds4),
                i + h / 6.0 * (di1 + 2.0 * di2 + 2.0 * di3 + di4),
                r + h / 6.0 * (dr1 + 2.0 * dr2 + 2.0 * dr3 + dr4));
    }

    private static int Count(int[,] people, int state)
    {
        int total = 0;
        foreach (int person in people)
        {
            if (person == state) total++;
        }
        return total;
    }

    /// <summary>Add one day to the chart: the grid's fractions, then the equations'.</summary>
    private static void PlotDay(TracedPlot chart, int day, int[,] people, (double S, double I, double R) y)
    {
        double total = people.Length;
        chart.Add("S grid", day, Count(people, Susceptible) / total);
        chart.Add("I grid", day, Count(people, Infected) / total);
        chart.Add("R grid", day, Count(people, Recovered) / total);
        chart.Add("S model", day, y.S);
        chart.Add("I model", day, y.I);
        chart.Add("R model", day, y.R);
    }

    /// <summary>Run both models for <paramref name="days"/> days, from the same starting fractions. The grid stops when nobody is infected.</summary>
    public static int[,] Epidemic(TracedGrid grid, TracedPlot chart, Tracer t, int[,] people, string mixing, double r0,
                                  double gamma, int days, Prng prng)
    {
        double beta = r0 * gamma / 4.0;
        double b = r0 * gamma;
        int total = people.Length;
        var y = ((double)Count(people, Susceptible) / total, (double)Count(people, Infected) / total,
                 (double)Count(people, Recovered) / total);
        PlotDay(chart, 0, people, y);
        for (int day = 1; day <= days; day++)
        {
            people = Spread(grid, people, mixing, beta, gamma, prng);
            for (int k = 0; k < Substeps; k++)
            {
                y = Rk4(y, b, gamma, 1.0 / Substeps);
            }
            t.Set("day", day);
            PlotDay(chart, day, people, y);
            if (Count(people, Infected) == 0)
            {
                t.Note($"Nobody on the grid is infected any more: {Count(people, Susceptible)} of {total} never caught it.");
                break;
            }
        }
        return people;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("path", "Infected");
        t.Legend("done", "Recovered");
        t.Legend("visited", "Vaccinated");
        int n = input.GetProperty("size").GetInt32();
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        TracedGrid grid = t.Grid("people", JsonSerializer.SerializeToElement(
            new { cells = Enumerable.Repeat(new string('.', n), n).ToArray() }));
        var people = new int[n, n];
        int vaccinated = input.GetProperty("vaccinated").GetInt32();
        for (int r = 0; r < n; r++)
        {
            for (int c = 0; c < n; c++)
            {
                if (prng.NextInt(100) < vaccinated)
                {
                    people[r, c] = Recovered;
                    grid.Mark(r, c, "visited");
                }
            }
        }
        foreach (JsonElement cell in input.GetProperty("infected").EnumerateArray())
        {
            int r = cell[0].GetInt32(), c = cell[1].GetInt32();
            people[r, c] = Infected;
            grid.Mark(r, c, "path");
        }
        TracedPlot chart = t.Plot("epidemic", ["S grid", "I grid", "R grid", "S model", "I model", "R model"], "day",
                                  "fraction of people");
        double r0 = input.GetProperty("r0").GetDouble();
        double gamma = input.GetProperty("gamma").GetDouble();
        t.Set("R0", r0);
        t.Set("beta", r0 * gamma / 4.0);
        t.Set("gamma", gamma);
        Epidemic(grid, chart, t, people, input.GetProperty("mixing").GetString()!, r0, gamma,
                 input.GetProperty("days").GetInt32(), prng);
    }
}

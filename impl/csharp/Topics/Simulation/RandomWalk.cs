// Random walks on the square lattice: at every step, move one unit up, right, down or left at random.
//
// After n steps a walker is typically about the square root of n from where it started, not n:
// the steps point every which way and mostly cancel. A self-avoiding walk never steps onto a site
// it has already visited, and so can walk itself into a dead end.
using System.Text.Json;
using Algoviz;

namespace Topics.Simulation;

public static class RandomWalk
{
    private static readonly int[] Dx = [0, 1, 0, -1]; // up, right, down, left
    private static readonly int[] Dy = [1, 0, -1, 0];
    private static readonly string[] Trails = ["tree", "active", "done", "pivot"]; // a colour for each walker's trail

    /// <summary>Several independent walkers, all starting at the origin and stepping together. Returns where they end.</summary>
    public static List<(int X, int Y)> RandomWalks(TracedPlane plane, TracedPlot chart, int walkers, int steps, Prng prng)
    {
        var x = new int[walkers];
        var y = new int[walkers];
        var points = new List<int>();
        for (int k = 0; k < walkers; k++)
        {
            points.Add(plane.Add(0, 0));
            plane.Group(points[k], k);
            plane.Path($"walker {k + 1}", [(0.0, 0.0)], state: Trails[k % Trails.Length]);
        }
        for (int n = 1; n <= steps; n++)
        {
            int total = 0; // the sum of the squared distances from the origin
            for (int k = 0; k < walkers; k++)
            {
                int d = prng.NextInt(4);
                x[k] += Dx[d];
                y[k] += Dy[d];
                plane.Move(points[k], x[k], y[k]);
                plane.Extend($"walker {k + 1}", x[k], y[k]);
                total += x[k] * x[k] + y[k] * y[k];
            }
            chart.Add("distance", n, Math.Sqrt((double)total / walkers));
            chart.Add("√n", n, Math.Sqrt(n));
        }
        return Enumerable.Range(0, walkers).Select(k => (x[k], y[k])).ToList();
    }

    /// <summary>
    /// One walker that only steps onto sites it has not visited. Stops after <paramref name="steps"/> or when it is trapped.
    /// Returns the sites it visited, in order.
    /// </summary>
    public static List<(int X, int Y)> SelfAvoidingWalk(TracedPlane plane, TracedPlot chart, Tracer t, int steps, Prng prng)
    {
        int x = 0, y = 0;
        var visited = new HashSet<(int, int)> { (0, 0) };
        var sites = new List<(int X, int Y)> { (0, 0) };
        int walker = plane.Add(0, 0);
        plane.Group(walker, 0);
        plane.Path("walker 1", [(0.0, 0.0)], state: Trails[0]);
        for (int n = 1; n <= steps; n++)
        {
            var free = new List<int>();
            for (int d = 0; d < 4; d++)
            {
                if (!visited.Contains((x + Dx[d], y + Dy[d])))
                {
                    free.Add(d);
                }
            }
            if (free.Count == 0)
            {
                plane.Mark(walker, "rejected");
                t.Note($"Trapped after {n - 1} steps: every neighbouring site has been visited already.");
                break;
            }
            int step = free[prng.NextInt(free.Count)];
            x += Dx[step];
            y += Dy[step];
            visited.Add((x, y));
            sites.Add((x, y));
            plane.Move(walker, x, y);
            plane.Extend("walker 1", x, y);
            t.Set("choices", free.Count);
            chart.Add("distance", n, Math.Sqrt(x * x + y * y));
            chart.Add("√n", n, Math.Sqrt(n));
        }
        return sites;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("lattice", input.GetProperty("plane"));
        TracedPlot chart = t.Plot("distance", ["distance", "√n"], "steps", "distance from the start");
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        if (input.GetProperty("self_avoiding").GetBoolean())
        {
            SelfAvoidingWalk(plane, chart, t, input.GetProperty("steps").GetInt32(), prng);
        }
        else
        {
            RandomWalks(plane, chart, input.GetProperty("walkers").GetInt32(), input.GetProperty("steps").GetInt32(), prng);
        }
    }
}

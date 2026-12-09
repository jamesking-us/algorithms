// The Gray-Scott model: two chemicals that react and diffuse, and spots or stripes that appear by themselves.
//
// Every cell of a grid holds amounts u and v of two chemicals. U is fed in at rate F; the reaction U + 2V -> 3V
// turns U into V at rate u * v * v; V is removed at rate F + k. Both spread to the neighbouring cells, U twice as
// fast as V. With dt = 1, each step computes, from the old grid,
//
//     u' = u + (Du * laplacian(u) - u * v * v + F * (1 - u))
//     v' = v + (Dv * laplacian(v) + u * v * v - (F + k) * v)
//
// where the laplacian is the weighted sum of the eight cells around (0.2 for each side, 0.05 for each corner)
// minus the cell itself. The grid wraps round at the edges. Small changes to F and k give spots that divide, worms,
// or nothing at all.
using System.Text.Json;
using Algoviz;

namespace Topics.Simulation;

public static class GrayScott
{
    private const double Side = 0.2;
    private const double Corner = 0.05;
    private const double Dead = 0.01; // below this everywhere, v has died out

    /// <summary>How much more of a chemical the cells around (r, c) hold than (r, c) itself, weighted.</summary>
    private static double Laplacian(double[,] a, int r, int c)
    {
        int n = a.GetLength(0);
        int up = (r + n - 1) % n, down = (r + 1) % n;
        int left = (c + n - 1) % n, right = (c + 1) % n;
        double sides = a[up, c] + a[r, right] + a[down, c] + a[r, left];
        double corners = a[up, left] + a[up, right] + a[down, right] + a[down, left];
        return Side * sides + Corner * corners - a[r, c];
    }

    /// <summary>One time step for every cell at once. Returns the new u and v.</summary>
    public static (double[,] U, double[,] V) Step(double[,] u, double[,] v, double feed, double kill, double du,
                                                  double dv)
    {
        int n = u.GetLength(0);
        var newU = new double[n, n];
        var newV = new double[n, n];
        for (int r = 0; r < n; r++)
        {
            for (int c = 0; c < n; c++)
            {
                double a = u[r, c];
                double b = v[r, c];
                double reaction = a * b * b;
                newU[r, c] = a + (du * Laplacian(u, r, c) - reaction + feed * (1.0 - a));
                newV[r, c] = b + (dv * Laplacian(v, r, c) + reaction - (feed + kill) * b);
            }
        }
        return (newU, newV);
    }

    /// <summary>The sum over all cells, in reading order.</summary>
    private static double Total(double[,] a)
    {
        double s = 0.0;
        foreach (double x in a)
        {
            s += x;
        }
        return s;
    }

    /// <summary>The largest value in any cell.</summary>
    private static double Largest(double[,] a)
    {
        double m = a[0, 0];
        foreach (double x in a)
        {
            if (x > m)
            {
                m = x;
            }
        }
        return m;
    }

    /// <summary>Colour the plane with v (row 0 of the grid along the top) and chart its average.</summary>
    private static void Show(TracedPlane plane, TracedPlot chart, Tracer t, double[,] v, int steps)
    {
        int n = v.GetLength(0);
        t.Set("step", steps);
        plane.SetField(n, n, (x, y) => v[n - 1 - (int)y, (int)x]);
        chart.Add("average v", steps, Total(v) / (n * n));
    }

    /// <summary>Run <paramref name="steps"/> steps, showing the grid every <paramref name="showEvery"/> of them, and stop early if v dies out. Returns v.</summary>
    public static double[,] Simulate(TracedPlane plane, TracedPlot chart, Tracer t, double[,] u, double[,] v,
                                     double feed, double kill, double du, double dv, int steps, int showEvery)
    {
        Show(plane, chart, t, v, 0);
        for (int s = 1; s <= steps; s++)
        {
            (u, v) = Step(u, v, feed, kill, du, dv);
            if (s % showEvery == 0 || s == steps)
            {
                Show(plane, chart, t, v, s);
                if (Largest(v) < Dead)
                {
                    t.Note("v is below 0.01 in every cell: the reaction has died out, and the grid will end up uniform.");
                    break;
                }
            }
        }
        return v;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int n = input.GetProperty("size").GetInt32();
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        var u = new double[n, n];
        var v = new double[n, n];
        for (int r = 0; r < n; r++)
        {
            for (int c = 0; c < n; c++)
            {
                u[r, c] = 1.0;
            }
        }
        int drops = input.GetProperty("drops").GetInt32();
        for (int k = 0; k < drops; k++)
        {
            int top = prng.NextInt(n);
            int left = prng.NextInt(n);
            for (int r = top; r < top + 3; r++)
            {
                for (int c = left; c < left + 3; c++)
                {
                    u[r % n, c % n] = 0.5;
                    v[r % n, c % n] = 0.5;
                }
            }
        }
        TracedPlane plane = t.Plane("v", JsonSerializer.SerializeToElement(
            new { x_min = 0, x_max = n - 1, y_min = 0, y_max = n - 1 }));
        TracedPlot chart = t.Plot("reaction", ["average v"], "step", "v");
        double feed = input.GetProperty("feed").GetDouble();
        double kill = input.GetProperty("kill").GetDouble();
        t.Set("F", feed);
        t.Set("k", kill);
        Simulate(plane, chart, t, u, v, feed, kill, input.GetProperty("du").GetDouble(), input.GetProperty("dv").GetDouble(),
                 input.GetProperty("steps").GetInt32(), input.GetProperty("show_every").GetInt32());
    }
}

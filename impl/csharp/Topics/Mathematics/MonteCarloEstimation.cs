// Monte Carlo estimation: estimate pi by throwing random points at a square and counting how many land inside a quarter circle.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class MonteCarloEstimation
{
    /// <summary>Points along the arc of radius 1 from (1, 0) to (0, 1), for drawing it.</summary>
    public static List<(double X, double Y)> QuarterCircle(int segments)
    {
        var arc = new List<(double X, double Y)>();
        for (int k = 0; k <= segments; k++)
        {
            double angle = Fmath.Pi / 2 * k / segments;
            arc.Add((Fmath.Cos(angle), Fmath.Sin(angle)));
        }
        return arc;
    }

    /// <summary>
    /// Return an estimate of pi from <paramref name="count"/> random points in the unit square.
    /// The quarter circle covers pi/4 of the square, so that is the share of points expected inside it.
    /// </summary>
    public static double EstimatePi(TracedPlane plane, TracedPlot chart, Tracer t, int count, Prng prng)
    {
        int inside = 0;
        double estimate = 0.0;
        for (int thrown = 1; thrown <= count; thrown++)
        {
            double x = prng.NextDouble();
            double y = prng.NextDouble();
            int point = plane.Add(x, y);
            if (x * x + y * y <= 1.0)
            {
                inside++;
                plane.Group(point, 0);
            }
            else
            {
                plane.Group(point, 1);
            }
            estimate = 4.0 * inside / thrown;
            chart.Add("estimate", thrown, estimate);
        }
        t.Set("points", count);
        t.Set("inside", inside);
        t.Set("estimate", estimate);
        return estimate;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int points = input.GetProperty("points").GetInt32();
        TracedPlane plane = t.Plane("square", input.GetProperty("plane"));
        plane.Path("quarter circle", QuarterCircle(32));
        TracedPlot chart = t.Plot("running estimate", ["estimate", "pi"], "points", "estimate");
        chart.Add("pi", 0, Fmath.Pi); // the true value, drawn as a level line to compare against
        chart.Add("pi", points, Fmath.Pi);
        EstimatePi(plane, chart, t, points, new Prng(input.GetProperty("seed").GetUInt64()));
    }
}

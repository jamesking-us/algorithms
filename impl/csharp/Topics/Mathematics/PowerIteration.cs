// Power iteration: multiply a vector by a matrix again and again, rescaling it to length 1, and it turns towards
// the direction the matrix stretches most: the eigenvector of the eigenvalue largest in size.
//
// Write the start as a mix of eigenvectors. Each multiplication scales every part by its eigenvalue, so
// after k steps the part along the dominant eigenvector has grown by its eigenvalue to the power k, more
// than any other. The Rayleigh quotient v · Av of the unit vector v then estimates that eigenvalue.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class PowerIteration
{
    /// <summary>
    /// Return the dominant eigenvalue of the 2×2 matrix, or null if the vector has not settled after maxSteps.
    /// The vector has settled when a step turns it by less than tolerance (allowing it to flip, which a
    /// negative eigenvalue does at every step).
    /// </summary>
    public static double? Iterate(TracedGrid matrix, double vx, double vy, double tolerance, int maxSteps,
        TracedPlane plane, TracedPlot chart, Tracer t)
    {
        double a = matrix.GetReal(0, 0);
        double b = matrix.GetReal(0, 1);
        double c = matrix.GetReal(1, 0);
        double d = matrix.GetReal(1, 1);
        double length = Math.Sqrt(vx * vx + vy * vy);
        vx /= length;
        vy /= length;
        int point = plane.Add(vx, vy, "v0");
        plane.Path("vector v", [(0.0, 0.0), (vx, vy)], state: "active");
        for (int step = 1; step <= maxSteps; step++)
        {
            double wx = a * vx + b * vy;
            double wy = c * vx + d * vy;
            plane.Path("image A v", [(0.0, 0.0), (wx, wy)], state: "frontier");
            double rayleigh = vx * wx + vy * wy; // v · Av, with v of length 1
            chart.Add("Rayleigh quotient", step, rayleigh);
            t.Set("Rayleigh quotient", rayleigh);
            length = Math.Sqrt(wx * wx + wy * wy);
            if (length == 0.0)
            {
                t.Note("A v is zero: v lies along an eigenvector whose eigenvalue is 0, and there is nothing to rescale");
                return null;
            }
            wx /= length;
            wy /= length;
            // How far v turned: the smaller of |w − v|² and |w + v|², so that a flip to −v counts as no turn.
            double minus = (wx - vx) * (wx - vx) + (wy - vy) * (wy - vy);
            double plus = (wx + vx) * (wx + vx) + (wy + vy) * (wy + vy);
            double turned = Math.Min(minus, plus);
            (vx, vy) = (wx, wy);
            plane.Mark(point, "visited");
            point = plane.Add(vx, vy, $"v{step}");
            plane.Path("vector v", [(0.0, 0.0), (vx, vy)], state: "active");
            if (turned <= tolerance * tolerance)
            {
                plane.Path("image A v", []);
                plane.Mark(point, "path");
                return rayleigh;
            }
        }
        t.Note($"After {maxSteps} steps v is still turning: no single direction has taken over");
        return null;
    }

    /// <summary>Points around the circle of radius 1, where every rescaled vector ends.</summary>
    public static List<(double X, double Y)> UnitCircle(int segments)
    {
        var circle = new List<(double X, double Y)>();
        for (int k = 0; k < segments; k++)
        {
            double angle = 2.0 * Fmath.Pi * k / segments;
            circle.Add((Fmath.Cos(angle), Fmath.Sin(angle)));
        }
        return circle;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Vector v");
        t.Legend("frontier", "Image A v");
        TracedPlane plane = t.Plane("vectors", input.GetProperty("plane"));
        plane.Path("unit circle", UnitCircle(48), closed: true);
        string[] labels = ["1", "2"];
        TracedGrid matrix = t.Grid("A", JsonSerializer.SerializeToElement(
            new { values = input.GetProperty("matrix"), row_labels = labels, col_labels = labels }));
        TracedPlot chart = t.Plot("estimates", ["Rayleigh quotient", "dominant eigenvalue"], "step", "estimate");
        int maxSteps = input.GetProperty("max_steps").GetInt32();
        if (input.TryGetProperty("eigenvalue", out JsonElement eigenvalue)) // the answer, when known, drawn as a level line to compare against
        {
            chart.Add("dominant eigenvalue", 1, eigenvalue.GetDouble());
            chart.Add("dominant eigenvalue", maxSteps, eigenvalue.GetDouble());
        }
        JsonElement start = input.GetProperty("start");
        Iterate(matrix, start[0].GetDouble(), start[1].GetDouble(), input.GetProperty("tolerance").GetDouble(), maxSteps,
            plane, chart, t);
    }
}

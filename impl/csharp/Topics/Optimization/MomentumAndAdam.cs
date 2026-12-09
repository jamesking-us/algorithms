// Momentum and Adam: gradient descent that remembers its earlier steps, raced against the plain kind.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class MomentumAndAdam
{
    /// <summary>
    /// A surface. With dx and dy measured from (Cx, Cy), f = A·dx² + B·dy² + Q·dy⁴.
    /// Positive A and B make a bowl. A negative B with a positive Q makes a saddle:
    /// a ridge along dy = 0 with a trough on either side of it.
    /// </summary>
    public readonly record struct Surface(double Cx, double Cy, double A, double B, double Q);

    // The trail of each method is drawn in the colour its line has on the chart.
    private static readonly string[] TrailColours = ["tree", "active", "done"];

    /// <summary>The function to minimise. Lower is better.</summary>
    public static double Value(Surface surface, double x, double y)
    {
        double dx = x - surface.Cx;
        double dy = y - surface.Cy;
        return surface.A * dx * dx + surface.B * dy * dy + surface.Q * dy * dy * dy * dy;
    }

    /// <summary>The slope at a position: how fast the value rises along x and along y. It points uphill.</summary>
    public static (double X, double Y) Gradient(Surface surface, double x, double y)
    {
        double dx = x - surface.Cx;
        double dy = y - surface.Cy;
        return (2.0 * surface.A * dx, 2.0 * surface.B * dy + 4.0 * surface.Q * dy * dy * dy);
    }

    /// <summary>A way of turning the gradient where it stands into the step to take.</summary>
    public interface IMethod
    {
        (double X, double Y) Step(double gx, double gy);
    }

    /// <summary>Plain gradient descent: every step is the rate times the gradient, downhill.</summary>
    public sealed class Plain(double rate) : IMethod
    {
        public (double X, double Y) Step(double gx, double gy) => (-rate * gx, -rate * gy);
    }

    /// <summary>Gradient descent with a velocity: each step keeps a fraction of the step before it.</summary>
    public sealed class Momentum(double rate, double keep) : IMethod
    {
        private double vx = 0.0;
        private double vy = 0.0;

        public (double X, double Y) Step(double gx, double gy)
        {
            // Slopes that keep their sign add up; slopes that keep changing sign cancel.
            vx = keep * vx - rate * gx;
            vy = keep * vy - rate * gy;
            return (vx, vy);
        }
    }

    /// <summary>Adam: for each coordinate, a running mean of the slope divided by its typical size.</summary>
    public sealed class Adam(double rate, double beta1, double beta2, double epsilon) : IMethod
    {
        private readonly double[] mean = [0.0, 0.0]; // running mean of each slope
        private readonly double[] square = [0.0, 0.0]; // running mean of each slope squared
        private double weight1 = 1.0; // beta1 to the power of the number of steps taken
        private double weight2 = 1.0; // beta2 to the same power

        public (double X, double Y) Step(double gx, double gy)
        {
            weight1 *= beta1;
            weight2 *= beta2;
            double[] slopes = [gx, gy];
            double[] move = [0.0, 0.0];
            for (int k = 0; k < 2; k++)
            {
                double slope = slopes[k];
                mean[k] = beta1 * mean[k] + (1.0 - beta1) * slope;
                square[k] = beta2 * square[k] + (1.0 - beta2) * slope * slope;
                // Both means start at zero, which drags them low at first. Dividing by one
                // minus the weight undoes exactly that.
                double fairMean = mean[k] / (1.0 - weight1);
                double fairSquare = square[k] / (1.0 - weight2);
                move[k] = -rate * fairMean / (Math.Sqrt(fairSquare) + epsilon);
            }
            return (move[0], move[1]);
        }
    }

    /// <summary>
    /// Run every method from the same start, one step each in turn. Return where each one ends.
    /// A method has settled, and takes no more steps, once the slope where it stands is below the tolerance.
    /// </summary>
    public static List<(double X, double Y)> Race(TracedPlane plane, TracedPlot chart, Tracer t, Surface surface,
        (double X, double Y) start, IReadOnlyList<string> names, IReadOnlyList<IMethod> methods, double tolerance,
        int maxSteps)
    {
        int count = methods.Count;
        var xs = new double[count];
        var ys = new double[count];
        var settled = new bool[count];
        var points = new List<int>();
        for (int k = 0; k < count; k++)
        {
            xs[k] = start.X;
            ys[k] = start.Y;
            int point = plane.Add(xs[k], ys[k], label: names[k]);
            plane.Group(point, k);
            plane.Path(names[k] + " trail", [(xs[k], ys[k])], state: TrailColours[k % 3]);
            chart.Add(names[k], 0, Value(surface, xs[k], ys[k]));
            points.Add(point);
        }

        int running = count;
        for (int step = 1; step <= maxSteps; step++)
        {
            if (running == 0)
            {
                break;
            }
            t.Set("step", step);
            for (int k = 0; k < count; k++)
            {
                if (settled[k])
                {
                    continue;
                }
                (double gx, double gy) = Gradient(surface, xs[k], ys[k]);
                if (Math.Sqrt(gx * gx + gy * gy) < tolerance)
                {
                    settled[k] = true;
                    running--;
                    t.Set(names[k] + " settled after", step - 1);
                    continue;
                }

                (double dx, double dy) = methods[k].Step(gx, gy);
                // A step that would leave the map stops at its edge.
                xs[k] = Math.Min(Math.Max(xs[k] + dx, plane.XMin), plane.XMax);
                ys[k] = Math.Min(Math.Max(ys[k] + dy, plane.YMin), plane.YMax);
                plane.Move(points[k], xs[k], ys[k]);
                plane.Extend(names[k] + " trail", xs[k], ys[k]);
                chart.Add(names[k], step, Value(surface, xs[k], ys[k]));
            }
        }

        var ends = new List<(double X, double Y)>();
        for (int k = 0; k < count; k++)
        {
            ends.Add((xs[k], ys[k]));
        }
        return ends;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        JsonElement shape = input.GetProperty("surface");
        var surface = new Surface(shape[0].GetDouble(), shape[1].GetDouble(), shape[2].GetDouble(),
            shape[3].GetDouble(), shape[4].GetDouble());
        TracedPlane plane = t.Plane("landscape", input.GetProperty("plane"));
        plane.SetField(33, 33, (x, y) => Value(surface, x, y));
        t.Note("Lower is better: all three methods start together and look for the lowest ground");
        string[] names = ["plain", "momentum", "Adam"];
        TracedPlot chart = t.Plot("value", names, "step", "value");
        IMethod[] methods =
        [
            new Plain(input.GetProperty("rate").GetDouble()),
            new Momentum(input.GetProperty("rate").GetDouble(), input.GetProperty("momentum").GetDouble()),
            new Adam(input.GetProperty("adam_rate").GetDouble(), input.GetProperty("beta1").GetDouble(),
                input.GetProperty("beta2").GetDouble(), input.GetProperty("epsilon").GetDouble()),
        ];
        JsonElement start = input.GetProperty("start");
        Race(plane, chart, t, surface, (start[0].GetDouble(), start[1].GetDouble()), names, methods,
            input.GetProperty("tolerance").GetDouble(), input.GetProperty("max_steps").GetInt32());
    }
}

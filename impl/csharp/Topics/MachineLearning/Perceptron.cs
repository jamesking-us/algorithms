// Perceptron: learn a straight line that separates two classes by correcting one mistake at a time.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class Perceptron
{
    /// <summary>Class 1 on the positive side of the line w1·x + w2·y + b = 0, class 0 otherwise.</summary>
    public static int Predict(double w1, double w2, double b, double x, double y) =>
        w1 * x + w2 * y + b > 0.0 ? 1 : 0;

    /// <summary>Two points on the line w1·x + w2·y + b = 0, on opposite edges of the plane. None if there is no line.</summary>
    private static (double X, double Y)[] Boundary(TracedPlane plane, double w1, double w2, double b)
    {
        if (w1 == 0.0 && w2 == 0.0)
        {
            return [];
        }
        if (Math.Abs(w2) >= Math.Abs(w1)) // closer to horizontal: one end on the left edge, one on the right
        {
            return
            [
                (plane.XMin, -(w1 * plane.XMin + b) / w2),
                (plane.XMax, -(w1 * plane.XMax + b) / w2),
            ];
        }
        return
        [
            (-(w2 * plane.YMin + b) / w1, plane.YMin),
            (-(w2 * plane.YMax + b) / w1, plane.YMax),
        ];
    }

    /// <summary>Return the weights w1, w2, b and whether an epoch passed without a mistake.</summary>
    public static (double W1, double W2, double B, bool Converged) Train(TracedPlane plane, TracedPlot chart, Tracer t,
        List<int> points, List<int> labels, int maxEpochs)
    {
        double w1 = 0.0;
        double w2 = 0.0;
        double b = 0.0;
        for (int epoch = 1; epoch <= maxEpochs; epoch++)
        {
            t.Set("epoch", epoch);
            int mistakes = 0;
            for (int i = 0; i < points.Count; i++)
            {
                plane.Probe(points[i]);
                double x = plane.X(points[i]);
                double y = plane.Y(points[i]);
                int error = labels[i] - Predict(w1, w2, b, x, y);
                if (error != 0)
                {
                    // The update rule: add the point to the weights if it should be on the
                    // positive side, subtract it if it should be on the other.
                    mistakes++;
                    plane.Mark(points[i], "active");
                    w1 += error * x;
                    w2 += error * y;
                    b += error;
                    plane.Path("boundary", Boundary(plane, w1, w2, b));
                    plane.Mark(points[i], "idle");
                }
            }
            chart.Add("mistakes", epoch, mistakes);
            if (mistakes == 0)
            {
                plane.Path("boundary", Boundary(plane, w1, w2, b), state: "path");
                return (w1, w2, b, true);
            }
        }
        t.Note($"Stopped at the limit of {maxEpochs} epochs: the last one still made mistakes");
        return (w1, w2, b, false);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("data", input.GetProperty("plane"));
        var points = new List<int>();
        var labels = new List<int>();
        foreach (JsonElement item in input.GetProperty("points").EnumerateArray())
        {
            int label = item[2].GetInt32();
            int point = plane.Add(item[0].GetDouble(), item[1].GetDouble());
            plane.Group(point, label);
            points.Add(point);
            labels.Add(label);
        }
        TracedPlot chart = t.Plot("mistakes", ["mistakes"], "epoch", "mistakes");
        Train(plane, chart, t, points, labels, input.GetProperty("max_epochs").GetInt32());
    }
}

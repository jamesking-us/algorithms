// Logistic regression: learn a line between two classes, and how sure to be, by gradient descent on log loss.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class LogisticRegression
{
    /// <summary>The average of -log(probability the model gave to the right class).</summary>
    public static double LogLoss(IReadOnlyList<double> xs, IReadOnlyList<double> ys, IReadOnlyList<int> labels,
        double w1, double w2, double b)
    {
        double total = 0.0;
        for (int i = 0; i < xs.Count; i++)
        {
            double z = w1 * xs[i] + w2 * ys[i] + b;
            double margin = labels[i] == 1 ? z : -z;
            // -log(sigmoid(margin)), written so that a confident wrong answer cannot ask for log(0).
            total += Fmath.Log(1.0 + Fmath.Exp(-margin));
        }
        return total / xs.Count;
    }

    /// <summary>How many points are on the wrong side of the line where the probability is one half.</summary>
    public static int Mistakes(IReadOnlyList<double> xs, IReadOnlyList<double> ys, IReadOnlyList<int> labels,
        double w1, double w2, double b)
    {
        int wrong = 0;
        for (int i = 0; i < xs.Count; i++)
        {
            int predicted = w1 * xs[i] + w2 * ys[i] + b > 0.0 ? 1 : 0;
            if (predicted != labels[i])
            {
                wrong++;
            }
        }
        return wrong;
    }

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

    /// <summary>Start with no line and take one step downhill on the loss per epoch. Return w1, w2 and b.</summary>
    public static (double W1, double W2, double B) Fit(TracedPlane plane, TracedPlot chart, Tracer t,
        IReadOnlyList<double> xs, IReadOnlyList<double> ys, IReadOnlyList<int> labels, double rate, int epochs)
    {
        double w1 = 0.0;
        double w2 = 0.0;
        double b = 0.0;
        int wrong = Mistakes(xs, ys, labels, w1, w2, b);
        t.Set("mistakes", wrong);
        chart.Add("loss", 0, LogLoss(xs, ys, labels, w1, w2, b));
        for (int epoch = 1; epoch <= epochs; epoch++)
        {
            // The slope of the loss: each point pulls in proportion to how wrong its probability is.
            double slope1 = 0.0;
            double slope2 = 0.0;
            double slopeB = 0.0;
            for (int i = 0; i < xs.Count; i++)
            {
                double error = Fmath.Sigmoid(w1 * xs[i] + w2 * ys[i] + b) - labels[i];
                slope1 += error * xs[i];
                slope2 += error * ys[i];
                slopeB += error;
            }
            w1 -= rate * slope1 / xs.Count;
            w2 -= rate * slope2 / xs.Count;
            b -= rate * slopeB / xs.Count;
            plane.Path("boundary", Boundary(plane, w1, w2, b));
            int stillWrong = Mistakes(xs, ys, labels, w1, w2, b);
            if (stillWrong != wrong)
            {
                wrong = stillWrong;
                t.Set("mistakes", wrong);
            }
            chart.Add("loss", epoch, LogLoss(xs, ys, labels, w1, w2, b));
        }
        return (w1, w2, b);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("data", input.GetProperty("plane"));
        var xs = new List<double>();
        var ys = new List<double>();
        var labels = new List<int>();
        foreach (JsonElement item in input.GetProperty("points").EnumerateArray())
        {
            int label = item[2].GetInt32();
            int point = plane.Add(item[0].GetDouble(), item[1].GetDouble());
            plane.Group(point, label);
            xs.Add(item[0].GetDouble());
            ys.Add(item[1].GetDouble());
            labels.Add(label);
        }
        TracedPlot chart = t.Plot("loss", ["loss"], "epoch", "log loss");
        Fit(plane, chart, t, xs, ys, labels, input.GetProperty("learning_rate").GetDouble(),
            input.GetProperty("epochs").GetInt32());
    }
}

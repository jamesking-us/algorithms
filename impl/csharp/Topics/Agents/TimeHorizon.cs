// Time horizon: every task has a length (how long it takes a skilled person, in minutes) and an outcome
// (the system passed or failed). Fit a logistic curve of success against the logarithm of the length by
// gradient descent, and read off the length at which the curve crosses 50 percent: the system's 50% time
// horizon.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class TimeHorizon
{
    private const double Ln2 = 0.6931471805599453;
    private const int Epochs = 300;
    private const double Rate = 0.5;
    private static readonly string[] State = ["target", "frontier"]; // the first and the second system's curves

    /// <summary>The length on a log scale: log2 of the minutes, so one unit is a doubling.</summary>
    public static double Doublings(double minutes) => Fmath.Log(minutes) / Ln2;

    /// <summary>The average of -log(probability the curve gave to what happened).</summary>
    public static double LogLoss(IReadOnlyList<double> xs, IReadOnlyList<int> passed, double centre, double bias,
        double slope)
    {
        double total = 0.0;
        for (int i = 0; i < xs.Count; i++)
        {
            double z = bias + slope * (xs[i] - centre);
            double margin = passed[i] == 1 ? z : -z;
            total += Fmath.Log(1.0 + Fmath.Exp(-margin));
        }
        return total / xs.Count;
    }

    /// <summary>The fitted probability of success, sampled across the plane.</summary>
    private static List<(double X, double Y)> Curve(TracedPlane plane, double centre, double bias, double slope)
    {
        var points = new List<(double X, double Y)>();
        for (int k = 0; k < 33; k++)
        {
            double x = plane.XMin + (plane.XMax - plane.XMin) * k / 32;
            points.Add((x, Fmath.Sigmoid(bias + slope * (x - centre))));
        }
        return points;
    }

    /// <summary>Gradient descent on the log loss of p(pass) = sigmoid(bias + slope * (x - centre)), where x
    /// is the log length and centre is the mean of the xs. Return centre, bias and slope.</summary>
    public static (double Centre, double Bias, double Slope) Fit(string name, string state,
        IReadOnlyList<double> xs, IReadOnlyList<int> passed, TracedPlane plane, TracedPlot chart)
    {
        int n = xs.Count;
        double centre = 0.0;
        foreach (double x in xs)
        {
            centre += x;
        }
        centre /= n;
        double bias = 0.0;
        double slope = 0.0;
        chart.Add(name, 0, LogLoss(xs, passed, centre, bias, slope));
        for (int epoch = 1; epoch <= Epochs; epoch++)
        {
            double gradBias = 0.0;
            double gradSlope = 0.0;
            for (int i = 0; i < n; i++)
            {
                double error = Fmath.Sigmoid(bias + slope * (xs[i] - centre)) - passed[i];
                gradBias += error;
                gradSlope += error * (xs[i] - centre);
            }
            bias -= Rate * gradBias / n;
            slope -= Rate * gradSlope / n;
            if (epoch <= 10 || epoch % 10 == 0) // every early step, then every tenth
            {
                plane.Path(name, Curve(plane, centre, bias, slope), false, state);
                chart.Add(name, epoch, LogLoss(xs, passed, centre, bias, slope));
            }
        }
        return (centre, bias, slope);
    }

    /// <summary>The log length at which the fitted curve crosses one half, or null if success does not fall
    /// with length.</summary>
    public static double? Horizon(double centre, double bias, double slope)
    {
        if (slope >= 0.0)
        {
            return null;
        }
        return centre - bias / slope;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("tasks", input.GetProperty("plane"));
        plane.Path("50%", [(plane.XMin, 0.5), (plane.XMax, 0.5)]);
        var systems = input.GetProperty("systems").EnumerateArray().ToList();
        TracedPlot chart = t.Plot("log loss", systems.Select(system => system.GetProperty("name").GetString()!).ToList(),
            "epoch", "log loss");
        for (int s = 0; s < systems.Count; s++)
        {
            string name = systems[s].GetProperty("name").GetString()!;
            t.Legend(State[s], name);
            var xs = new List<double>();
            var passed = new List<int>();
            foreach (JsonElement task in systems[s].GetProperty("tasks").EnumerateArray())
            {
                double x = Doublings(task[0].GetInt32());
                int outcome = task[1].GetInt32();
                // Passes sit along the top and fails along the bottom; the second system a little inside.
                int point = plane.Add(x, outcome == 1 ? 1.0 - 0.06 * s : 0.06 * s);
                plane.Mark(point, State[s]);
                xs.Add(x);
                passed.Add(outcome);
            }
            var (centre, bias, slope) = Fit(name, State[s], xs, passed, plane, chart);
            double? crossing = Horizon(centre, bias, slope);
            double shortest = xs[0];
            double longest = xs[0];
            foreach (double x in xs)
            {
                if (x < shortest)
                {
                    shortest = x;
                }
                if (x > longest)
                {
                    longest = x;
                }
            }
            if (crossing is not double at || at > longest + 6.0 || at < shortest - 6.0)
            {
                t.Note($"{name}: the fitted curve does not cross 50% anywhere near these task lengths, "
                    + "so they give no horizon");
                continue;
            }
            int minutes = (int)(Fmath.Exp(at * Ln2) + 0.5);
            if (plane.XMin <= at && at <= plane.XMax)
            {
                int marker = plane.Add(at, 0.5, $"{name}: {minutes} min", "diamond");
                plane.Mark(marker, State[s]);
            }
            t.Set($"horizon of {name} (minutes)", minutes);
            if (at > longest)
            {
                t.Note($"{name}: the curve crosses 50% at about {minutes} minutes, beyond the longest task tried. "
                    + "That is an extrapolation: the suite needs longer tasks to pin it down");
            }
            else if (at < shortest)
            {
                t.Note($"{name}: the curve crosses 50% at about {minutes} minutes, below the shortest task tried. "
                    + "That is an extrapolation: the suite needs shorter tasks to pin it down");
            }
            else
            {
                t.Note($"{name}: the curve crosses 50% at about {minutes} minutes, its 50% time horizon");
            }
        }
    }
}

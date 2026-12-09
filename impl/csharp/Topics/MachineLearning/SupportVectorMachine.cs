// Support vector machine: the line between two classes with the widest margin, found by sequential minimal optimisation.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

/// <summary>
/// A linear support vector machine trained in its dual form.
/// Each point k has a class y_k of +1 or -1 and a multiplier alpha_k between 0 and C, and the
/// multipliers always balance: Σ alpha_k·y_k = 0. The line is w·p + b = 0 with
/// w = Σ alpha_k·y_k·p_k, so only points with alpha above zero, the support vectors, shape it.
/// </summary>
public sealed class SupportVectorMachine(TracedPlane plane, TracedGrid alphas, Tracer t, List<int> points, List<int> signs, double c)
{
    private const double Tolerance = 0.001; // stop when no pair of points breaks the optimality conditions by more than this

    private readonly double[] _alpha = new double[points.Count];
    private readonly int[] _markers = Enumerable.Repeat(-1, points.Count).ToArray(); // the diamond over each support vector, or -1
    private double _w1;
    private double _w2;
    private double _b;

    /// <summary>Two points on the line w1·x + w2·y + b = level, on opposite edges of the plane. None if there is no line.</summary>
    private static (double X, double Y)[] Line(TracedPlane plane, double w1, double w2, double b, double level)
    {
        if (w1 == 0.0 && w2 == 0.0)
        {
            return [];
        }
        if (Math.Abs(w2) >= Math.Abs(w1)) // closer to horizontal: one end on the left edge, one on the right
        {
            return
            [
                (plane.XMin, (level - b - w1 * plane.XMin) / w2),
                (plane.XMax, (level - b - w1 * plane.XMax) / w2),
            ];
        }
        return
        [
            ((level - b - w2 * plane.YMin) / w1, plane.YMin),
            ((level - b - w2 * plane.YMax) / w1, plane.YMax),
        ];
    }

    /// <summary>The kernel: here the plain dot product of two points.</summary>
    private double Dot(int i, int j) =>
        plane.X(points[i]) * plane.X(points[j]) + plane.Y(points[i]) * plane.Y(points[j]);

    /// <summary>The b that would put point k exactly on its own margin line: y_k - w·p_k.</summary>
    private double Offset(int k) => signs[k] - (_w1 * plane.X(points[k]) + _w2 * plane.Y(points[k]));

    /// <summary>w·p + b for point k: positive on the +1 side of the line.</summary>
    private double Score(int k) => _w1 * plane.X(points[k]) + _w2 * plane.Y(points[k]) + _b;

    /// <summary>Whether alpha_k·y_k may grow: alpha_k is below C for a +1 point, above 0 for a -1 point.</summary>
    private bool CanRaise(int k) => signs[k] > 0 ? _alpha[k] < c : _alpha[k] > 0.0;

    /// <summary>Whether alpha_k·y_k may shrink.</summary>
    private bool CanLower(int k) => signs[k] > 0 ? _alpha[k] > 0.0 : _alpha[k] < c;

    /// <summary>
    /// The maximal violating pair: of the points free to move, i asks for the largest b and j for the smallest.
    /// At the optimum no point that may be raised asks for more than any point that may be
    /// lowered, and b sits between the two. Returns i, j and what they ask for; -1 if there is none.
    /// </summary>
    private (int I, int J, double High, double Low) WorstPair()
    {
        int i = -1;
        int j = -1;
        double high = 0.0;
        double low = 0.0;
        for (int k = 0; k < points.Count; k++)
        {
            double value = Offset(k);
            if (CanRaise(k) && (i < 0 || value > high))
            {
                i = k;
                high = value;
            }
            if (CanLower(k) && (j < 0 || value < low))
            {
                j = k;
                low = value;
            }
        }
        return (i, j, high, low);
    }

    /// <summary>Draw the line and the two margin lines, where the score is +1 and -1.</summary>
    private void Show()
    {
        plane.Path("boundary", Line(plane, _w1, _w2, _b, 0.0), state: "path");
        plane.Path("margin +1", Line(plane, _w1, _w2, _b, 1.0));
        plane.Path("margin -1", Line(plane, _w1, _w2, _b, -1.0));
    }

    /// <summary>Put a diamond over point k while it is a support vector, and take it away when it stops being one.</summary>
    private void MarkSupport(int k)
    {
        if (_alpha[k] > 0.0 && _markers[k] < 0)
        {
            _markers[k] = plane.Add(plane.X(points[k]), plane.Y(points[k]), null, "diamond");
            plane.Group(_markers[k], (signs[k] + 1) / 2);
        }
        else if (_alpha[k] == 0.0 && _markers[k] >= 0)
        {
            plane.Remove(_markers[k]);
            _markers[k] = -1;
        }
    }

    /// <summary>Move alpha_i and alpha_j together, keeping Σ alpha·y = 0, as far as helps and the limits 0 and C allow.</summary>
    private void Step(int i, int j, double high, double low)
    {
        // Along this direction w changes by d·(p_i - p_j), and the objective is a parabola in d.
        double curvature = Dot(i, i) + Dot(j, j) - 2.0 * Dot(i, j);
        if (curvature <= 0.0)
        {
            curvature = 1e-12; // two points in the same place: the objective is a straight line, so go to a limit
        }
        double d = (high - low) / curvature;
        double roomI = signs[i] > 0 ? c - _alpha[i] : _alpha[i];
        double roomJ = signs[j] > 0 ? _alpha[j] : c - _alpha[j];
        d = Math.Min(d, Math.Min(roomI, roomJ));

        _alpha[i] = _alpha[i] + signs[i] * d;
        _alpha[j] = _alpha[j] - signs[j] * d;
        if (d == roomI)
        {
            _alpha[i] = signs[i] > 0 ? c : 0.0; // land exactly on the limit
        }
        if (d == roomJ)
        {
            _alpha[j] = signs[j] > 0 ? 0.0 : c;
        }
        alphas.SetReal(0, i, _alpha[i]);
        alphas.SetReal(0, j, _alpha[j]);
        _w1 += d * (plane.X(points[i]) - plane.X(points[j]));
        _w2 += d * (plane.Y(points[i]) - plane.Y(points[j]));
    }

    /// <summary>Improve the worst pair until no pair breaks the conditions by more than the tolerance. Whether that happened.</summary>
    public bool Train(int maxSteps)
    {
        for (int steps = 0; steps <= maxSteps; steps++)
        {
            var (i, j, high, low) = WorstPair();
            if (i >= 0 && j >= 0)
            {
                _b = (high + low) / 2.0; // b halfway between what the two sides ask for
            }
            if (steps > 0)
            {
                Show();
            }
            if (i < 0 || j < 0 || high - low < Tolerance)
            {
                return true;
            }
            if (steps == maxSteps)
            {
                return false;
            }
            t.Set("violation", high - low);
            plane.Pair(points[i], points[j]);
            Step(i, j, high, low);
            MarkSupport(i);
            MarkSupport(j);
        }
        return false;
    }

    public int SupportVectors() => _alpha.Count(a => a > 0.0);

    /// <summary>Points on the wrong side of the line, or on it.</summary>
    public int TrainingErrors()
    {
        int wrong = 0;
        for (int k = 0; k < points.Count; k++)
        {
            if (signs[k] * Score(k) <= 0.0)
            {
                wrong++;
            }
        }
        return wrong;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("data", input.GetProperty("plane"));
        var points = new List<int>();
        var signs = new List<int>();
        foreach (JsonElement item in input.GetProperty("points").EnumerateArray())
        {
            int label = item[2].GetInt32();
            int point = plane.Add(item[0].GetDouble(), item[1].GetDouble(), (points.Count + 1).ToString());
            plane.Group(point, label);
            points.Add(point);
            signs.Add(label == 1 ? 1 : -1);
        }
        TracedGrid alphas = t.Table("alpha", ["alpha"], Enumerable.Range(1, points.Count).Select(k => k.ToString()).ToList());
        t.Set("C", input.GetProperty("c"));

        int maxSteps = input.GetProperty("max_steps").GetInt32();
        var machine = new SupportVectorMachine(plane, alphas, t, points, signs, input.GetProperty("c").GetDouble());
        if (!machine.Train(maxSteps))
        {
            t.Note($"Stopped at the limit of {maxSteps} steps: some pair still breaks the conditions");
        }
        t.Set("violation", null);
        t.Set("support vectors", machine.SupportVectors());
        t.Set("training errors", machine.TrainingErrors());
    }
}

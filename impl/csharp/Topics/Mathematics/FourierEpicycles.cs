// Fourier epicycles: redraw a closed outline with a chain of rotating circles.
//
// Read the outline's n points as complex numbers z = x + iy and take their discrete Fourier transform by
// the direct sum. Coefficient c_k is a circle: its size is the radius, its angle is where the radius
// starts, and k is how many times it turns while the outline is traced once (backwards for the upper half
// of the k). Joined tip to tail and all turning at once, the n circles pass through every point. Keeping
// only the largest few gives the closest outline that so few circles can draw.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

/// <summary>The transform of an outline, and the circles it stands for, largest first.</summary>
public sealed class FourierEpicycles
{
    private const double Tau = 6.283185307179586;
    private const int Rows = 8; // how many of the largest circles the table lists
    private const int TurnsColumn = 0, RadiusColumn = 1; // its columns

    /// <summary>The square root by Newton's iteration, written out so that all four languages get the same digits.
    /// Starting above the root, each step at least halves the distance to it, and 60 steps are plenty for the
    /// sizes met here. In your own code, call the library's sqrt.</summary>
    public static double SquareRoot(double value)
    {
        if (value <= 0.0)
        {
            return 0.0;
        }
        double root = (value + 1.0) / 2.0; // never below the true root
        for (int i = 0; i < 60; i++)
        {
            root = (root + value / root) / 2.0;
        }
        return root;
    }

    /// <summary>A number that is not negative, to two decimal places.</summary>
    public static string TwoPlaces(double value)
    {
        int hundredths = (int)(value * 100.0 + 0.5);
        return $"{hundredths / 100}.{hundredths / 10 % 10}{hundredths % 10}";
    }

    private readonly double[] _xs;
    private readonly double[] _ys;
    private readonly int _n;
    private readonly List<double> _re = [];
    private readonly List<double> _im = [];

    /// <summary>The circles in order of size. Coefficient 0 does not turn: it is the centre everything hangs from.</summary>
    public List<int> Order { get; }

    public FourierEpicycles(double[] xs, double[] ys)
    {
        _xs = xs;
        _ys = ys;
        _n = xs.Length;
        Transform();
        Order = Enumerable.Range(1, _n - 1).OrderByDescending(Size2).ThenBy(k => k).ToList();
    }

    /// <summary>c_k = (1/n) * the sum over j of z_j * e^(-2 pi i k j / n), for every k.</summary>
    private void Transform()
    {
        int n = _n;
        for (int k = 0; k < n; k++)
        {
            double sumRe = 0.0;
            double sumIm = 0.0;
            for (int j = 0; j < n; j++)
            {
                double angle = Tau * (k * j % n) / n;
                double c = Fmath.Cos(angle);
                double s = Fmath.Sin(angle);
                sumRe += _xs[j] * c + _ys[j] * s; // (x + iy)(c - is)
                sumIm += _ys[j] * c - _xs[j] * s;
            }
            _re.Add(sumRe / n);
            _im.Add(sumIm / n);
        }
    }

    /// <summary>The squared radius of circle k.</summary>
    public double Size2(int k) => _re[k] * _re[k] + _im[k] * _im[k];

    /// <summary>How often circle k turns per trip round the outline: the upper half of the k turn backwards.</summary>
    public int Turns(int k) => k <= _n / 2 ? k : k - _n;

    /// <summary>The joints of the chain of the largest circles, a given step of the way round: the centre, then
    /// the end of each radius in turn. The last joint is the pen.</summary>
    public List<(double X, double Y)> Chain(int circles, int step, int steps)
    {
        double x = _re[0];
        double y = _im[0];
        List<(double X, double Y)> joints = [(x, y)];
        foreach (int k in Order.Take(circles))
        {
            int turns = Turns(k);
            double angle = Tau * (Math.Abs(turns) * step % steps) / steps;
            double c = Fmath.Cos(angle);
            double s = turns >= 0 ? Fmath.Sin(angle) : -Fmath.Sin(angle);
            x += _re[k] * c - _im[k] * s; // (re + i im)(c + is)
            y += _re[k] * s + _im[k] * c;
            joints.Add((x, y));
        }
        return joints;
    }

    /// <summary>The root-mean-square distance from the outline's points to where the pen is at their moments.</summary>
    public double Error(int circles)
    {
        double total = 0.0;
        for (int j = 0; j < _n; j++)
        {
            (double x, double y) = Chain(circles, j, _n)[^1];
            total += (x - _xs[j]) * (x - _xs[j]) + (y - _ys[j]) * (y - _ys[j]);
        }
        return SquareRoot(total / _n);
    }

    /// <summary>How far (x, y) lies outside the smallest upright box round the outline; 0 if it is inside.</summary>
    private static double Outside(double[] xs, double[] ys, double x, double y)
    {
        double over = 0.0;
        foreach (double gap in new[] { xs.Min() - x, x - xs.Max(), ys.Min() - y, y - ys.Max() })
        {
            if (gap > over)
            {
                over = gap;
            }
        }
        return over;
    }

    /// <summary>Turn the chain once, drawing it every few steps and the pen's path at every step. Returns how far
    /// the pen strays outside the outline's box.</summary>
    private double Draw(int circles, int steps, int armEvery, TracedPlane plane)
    {
        plane.Path("pen", [], state: "path");
        double strayed = 0.0;
        for (int step = 0; step <= steps; step++)
        {
            List<(double X, double Y)> joints = Chain(circles, step % steps, steps);
            if (step % armEvery == 0)
            {
                plane.Path("chain", joints, state: "active");
            }
            (double x, double y) = joints[^1];
            plane.Extend("pen", x, y);
            double over = Outside(_xs, _ys, x, y);
            if (over > strayed)
            {
                strayed = over;
            }
        }
        return strayed;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Chain of radii");
        t.Legend("path", "Path of the pen");
        t.Legend("done", "Circle in use");
        double[] xs = input.GetProperty("points").EnumerateArray().Select(p => p[0].GetDouble()).ToArray();
        double[] ys = input.GetProperty("points").EnumerateArray().Select(p => p[1].GetDouble()).ToArray();
        TracedPlane plane = t.Plane("drawing", input.GetProperty("plane"));
        plane.Path("outline", xs.Zip(ys, (x, y) => (x, y)), closed: true);
        var epicycles = new FourierEpicycles(xs, ys);
        int rows = Math.Min(Rows, xs.Length - 1);
        TracedGrid table = t.Table("circles", Enumerable.Range(1, rows).Select(i => $"{i}").ToList(), ["turns", "radius"]);
        TracedPlot chart = t.Plot("error", ["rms error"], "circles", "distance");
        t.Set("points", xs.Length);
        for (int i = 0; i < rows; i++)
        {
            int k = epicycles.Order[i];
            table.Set(i, TurnsColumn, epicycles.Turns(k));
            double radius = SquareRoot(epicycles.Size2(k));
            table.SetReal(i, RadiusColumn, (int)(radius * 100.0 + 0.5) / 100.0); // to two places
        }
        chart.Add("rms error", 0, epicycles.Error(0));
        int steps = input.GetProperty("steps").GetInt32();
        int armEvery = input.GetProperty("arm_every").GetInt32();
        int used = 0;
        foreach (JsonElement item in input.GetProperty("circles").EnumerateArray())
        {
            int circles = item.GetInt32();
            t.Set("circles", circles);
            for (int i = used; i < Math.Min(circles, rows); i++)
            {
                table.Mark(i, TurnsColumn, "done");
            }
            for (int i = Math.Min(circles, rows); i < used; i++)
            {
                table.Mark(i, TurnsColumn, "idle");
            }
            used = Math.Min(circles, rows);
            double strayed = epicycles.Draw(circles, steps, armEvery, plane);
            chart.Add("rms error", circles, epicycles.Error(circles));
            t.Set("furthest outside the outline's box", TwoPlaces(strayed));
        }
    }
}

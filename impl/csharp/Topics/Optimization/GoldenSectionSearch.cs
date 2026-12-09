// Golden-section search: shrink a bracket around the minimum of a one-dimensional function, one new evaluation per step.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class GoldenSectionSearch
{
    /// <summary>
    /// 1/φ, where φ = (1 + √5) / 2 is the golden ratio. It is the one share of the bracket for which the
    /// interior point that survives a step sits exactly where the next step needs it.
    /// </summary>
    private const double InvPhi = 0.6180339887498949;

    /// <summary>The polynomial c0 + c1·x + c2·x² + ..., evaluated from the highest power down (Horner's rule).</summary>
    public static double Value(double[] coefficients, double x)
    {
        double total = 0.0;
        for (int k = coefficients.Length - 1; k >= 0; k--)
        {
            total = total * x + coefficients[k];
        }
        return total;
    }

    /// <summary>Shrink [a, b] until it is narrower than the tolerance. Return its midpoint.</summary>
    public static double Search(TracedPlane plane, TracedPlot chart, Tracer t, double[] coefficients, double a, double b,
        double tolerance, int maxSteps)
    {
        double baseline = plane.YMin;
        int left = plane.Add(a, baseline, label: "a", shape: "diamond");
        int right = plane.Add(b, baseline, label: "b", shape: "diamond");
        plane.Path("bracket", [(a, baseline), (b, baseline)], state: "frontier");
        // Two interior points, each the golden share of the bracket in from one end.
        double c = b - InvPhi * (b - a);
        double d = a + InvPhi * (b - a);
        double fc = Value(coefficients, c);
        double fd = Value(coefficients, d);
        int innerC = plane.Add(c, fc, label: "c");
        plane.Probe(innerC);
        int innerD = plane.Add(d, fd, label: "d");
        plane.Probe(innerD);
        int evaluations = 2;
        t.Set("evaluations", evaluations);
        chart.Add("width", 0, b - a);

        for (int step = 1; step <= maxSteps; step++)
        {
            if (b - a < tolerance)
            {
                break;
            }
            t.Set("step", step);
            plane.Pair(innerC, innerD);
            if (fc < fd)
            {
                // The minimum cannot lie right of d: d becomes the new right end, c the new d.
                b = d;
                plane.Move(right, b, baseline);
                d = c;
                fd = fc;
                plane.Move(innerD, d, fd);
                c = b - InvPhi * (b - a);
                fc = Value(coefficients, c);
                plane.Move(innerC, c, fc);
                plane.Probe(innerC);
            }
            else
            {
                // The minimum cannot lie left of c: c becomes the new left end, d the new c.
                a = c;
                plane.Move(left, a, baseline);
                c = d;
                fc = fd;
                plane.Move(innerC, c, fc);
                d = a + InvPhi * (b - a);
                fd = Value(coefficients, d);
                plane.Move(innerD, d, fd);
                plane.Probe(innerD);
            }
            evaluations++;
            t.Set("evaluations", evaluations);
            plane.Path("bracket", [(a, baseline), (b, baseline)], state: "frontier");
            chart.Add("width", step, b - a);
        }

        if (b - a >= tolerance)
        {
            t.Note($"Reached the steps limit, {maxSteps}");
        }
        double middle = (a + b) / 2.0;
        int answer = plane.Add(middle, Value(coefficients, middle), label: "minimum", shape: "diamond");
        plane.Mark(answer, "path");
        t.Set("minimum at", middle);
        return middle;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        double[] coefficients = input.GetProperty("coefficients").EnumerateArray().Select(c => c.GetDouble()).ToArray();
        TracedPlane plane = t.Plane("function", input.GetProperty("plane"));
        JsonElement bracket = input.GetProperty("bracket");
        double a = bracket[0].GetDouble();
        double b = bracket[1].GetDouble();
        // The curve itself, for the reader. The search sees only the values it asks for.
        const int samples = 48;
        var curve = new List<(double X, double Y)>();
        for (int k = 0; k <= samples; k++)
        {
            double x = a + (b - a) * k / samples;
            curve.Add((x, Value(coefficients, x)));
        }
        plane.Path("f(x)", curve);
        TracedPlot chart = t.Plot("bracket", ["width"], "step", "width of the bracket");
        Search(plane, chart, t, coefficients, a, b, input.GetProperty("tolerance").GetDouble(),
            input.GetProperty("max_steps").GetInt32());
    }
}

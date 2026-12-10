// CORDIC: compute the cosine and sine of an angle with nothing but shifts, additions and a small table.
//
// Rotate the vector (1, 0) towards the angle in steps of ±atan(2^−i), for i = 0, 1, 2, ... A rotation by
// atan(2^−i) multiplies by cos(atan(2^−i)) and adds 2^−i times the swapped vector; leave out the cosine
// factor and what remains is a shift and an add. Each step turns whichever way reduces the angle still
// to go. The steps skipped the same factor every time, so at the end the vector is too long by a known
// gain, 1/K ≈ 1.6468, and one multiplication by K puts it back on the unit circle.
//
// Numbers are fixed point, as in hardware: whole numbers in units of 2^−16.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class Cordic
{
    private const int Bits = 16;
    private const long One = 1L << Bits; // 1.0 in fixed point
    /// <summary>atan(2^−i) in units of 2^−16 radians, for i = 0 .. 15: the table a CORDIC unit keeps in ROM.</summary>
    private static readonly long[] Angles = [51472, 30386, 16055, 8150, 4091, 2047, 1024, 512, 256, 128, 64, 32, 16, 8, 4, 2];
    private const long QuarterTurn = 102944; // π/2 in units of 2^−16
    // The columns of the steps table.
    private const int Atan = 0, D = 1, X = 2, Y = 3, Left = 4;

    /// <summary>
    /// The square root by Newton's iteration.
    /// Written out, with a fixed number of steps, so that all four languages of this site compute
    /// exactly the same digits. In your own code, call the library's sqrt.
    /// </summary>
    public static double SquareRoot(double value)
    {
        if (value <= 0.0)
        {
            return 0.0;
        }
        double root = (value + 1.0) / 2.0; // never below the true root
        for (int step = 0; step < 60; step++)
        {
            root = (root + value / root) / 2.0;
        }
        return root;
    }

    /// <summary>K = the product of cos(atan(2^−i)) = 1/√(1 + 2^−2i) over the steps, in fixed point.</summary>
    public static long Gain(int steps)
    {
        double k = 1.0;
        double scale = 1.0;
        for (int i = 0; i < steps; i++)
        {
            k /= SquareRoot(1.0 + scale * scale);
            scale /= 2.0;
        }
        return (long)(k * One + 0.5);
    }

    /// <summary>A fixed-point number as a double.</summary>
    private static double Real(long value) => (double)value / (double)One;

    /// <summary>A fixed-point angle in radians, in degrees.</summary>
    private static double Degrees(long angle) => Real(angle) * 180.0 / Fmath.Pi;

    /// <summary>
    /// Return (cos, sin) of the fixed-point angle, in fixed point. |angle| must be at most π.
    /// With prescale the vector starts at (K, 0) instead of (1, 0), as in hardware, and comes out the right
    /// length without the final multiplication.
    /// </summary>
    public static (long Cos, long Sin) Rotate(long angle, int steps, bool prescale, TracedGrid table, TracedPlane plane,
        TracedPlot chart, Tracer t)
    {
        long k = Gain(steps);
        t.Set("K", Real(k));
        long x = prescale ? k : One;
        long y = 0;
        long z = angle; // the angle still to turn
        // The steps can turn at most about 99.9°: reach the rest of the circle with an exact quarter turn first.
        if (z > QuarterTurn)
        {
            (x, y) = (-y, x);
            z -= QuarterTurn;
            t.Note("More than 90° to go: turn a quarter first, which only swaps x and y");
        }
        else if (z < -QuarterTurn)
        {
            (x, y) = (y, -x);
            z += QuarterTurn;
            t.Note("More than 90° the other way: turn a quarter first, which only swaps x and y");
        }
        int tip = plane.Add(Real(x), Real(y), "start");
        plane.Path("vector", [(0.0, 0.0), (Real(x), Real(y))], state: "active");
        chart.Add("angle left", 0, Degrees(z));
        for (int i = 0; i < steps; i++)
        {
            int d = z >= 0 ? 1 : -1; // turn towards the target
            table.SetReal(i, Atan, Degrees(Angles[i]));
            table.Set(i, D, d);
            (x, y) = (x - d * (y >> i), y + d * (x >> i)); // rotate by d·atan(2^−i) and stretch by √(1 + 2^−2i)
            z -= d * Angles[i];
            table.SetReal(i, X, Real(x));
            table.SetReal(i, Y, Real(y));
            table.SetReal(i, Left, Degrees(z));
            chart.Add("angle left", i + 1, Degrees(z));
            plane.Mark(tip, "visited");
            tip = plane.Add(Real(x), Real(y), $"{i + 1}");
            plane.Path("vector", [(0.0, 0.0), (Real(x), Real(y))], state: "active");
        }
        if (!prescale)
        {
            t.Set("length", SquareRoot(Real(x) * Real(x) + Real(y) * Real(y)));
            x = (x * k) >> Bits; // undo the stretching of all the steps at once
            y = (y * k) >> Bits;
            t.Note("Multiply by K to undo the stretch of every step: the vector returns to the unit circle");
        }
        else
        {
            t.Note("The vector started K long, so the stretch of the steps has brought it to the unit circle");
        }
        plane.Mark(tip, "visited");
        tip = plane.Add(Real(x), Real(y), "cos, sin", "diamond");
        plane.Mark(tip, "path");
        plane.Path("vector", [(0.0, 0.0), (Real(x), Real(y))], state: "path");
        t.Set("cos", Real(x));
        t.Set("sin", Real(y));
        return (x, y);
    }

    /// <summary>Points around the circle of radius 1, where the answer lies.</summary>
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
        t.Legend("active", "Vector");
        t.Legend("path", "Result");
        int steps = input.GetProperty("steps").GetInt32();
        double radians = input.GetProperty("degrees").GetDouble() * Fmath.Pi / 180.0;
        long angle = radians >= 0 ? (long)(radians * One + 0.5) : -(long)(-radians * One + 0.5);
        t.Set("angle", input.GetProperty("degrees").GetDouble());
        TracedPlane plane = t.Plane("rotation", input.GetProperty("plane"));
        plane.Path("unit circle", UnitCircle(48), closed: true);
        plane.Path("target", [(0.0, 0.0), (1.2 * Fmath.Cos(radians), 1.2 * Fmath.Sin(radians))]);
        string[] rows = Enumerable.Range(0, steps).Select(i => $"{i}").ToArray();
        TracedGrid table = t.Table("steps", rows, ["atan 2^-i (°)", "d", "x", "y", "angle left (°)"]);
        TracedPlot chart = t.Plot("angle", ["angle left"], "step", "degrees");
        bool prescale = input.TryGetProperty("prescale", out JsonElement flag) && flag.GetBoolean();
        Rotate(angle, steps, prescale, table, plane, chart, t);
    }
}

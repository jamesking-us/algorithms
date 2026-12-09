// Box-Muller transform: turn two independent uniform random numbers into two independent normal ones.
//
// Read the uniform pair (u1, u2) as a point in polar form: the angle is 2π·u2, a uniform direction, and
// the radius is sqrt(−2 ln u1). That radius makes the squared distance from the origin exponentially
// distributed, which is exactly how far a pair of independent standard normal numbers lies from (0, 0).
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class BoxMullerTransform
{
    private const double Lowest = -3.0; // the histogram counts samples from -3 to 3 in bins of width 0.5
    private const double Width = 0.5;

    /// <summary>Two independent standard normal numbers from two uniform ones, u1 in (0, 1] and u2 in [0, 1).</summary>
    public static (double Z0, double Z1) BoxMuller(double u1, double u2)
    {
        double radius = Math.Sqrt(-2.0 * Fmath.Log(u1));
        double angle = 2.0 * Fmath.Pi * u2;
        return (radius * Fmath.Cos(angle), radius * Fmath.Sin(angle));
    }

    /// <summary>Add z to its bin. Return false if it lies outside the bins.</summary>
    public static bool Count(TracedArray histogram, double z)
    {
        int position = (int)Math.Floor((z - Lowest) / Width);
        if (position < 0 || position >= histogram.Length)
        {
            return false;
        }
        histogram.Set(position, histogram.Peek(position) + 1);
        return true;
    }

    /// <summary>Draw <paramref name="pairs"/> uniform pairs, transform each and count the results. Return the normal numbers in order.</summary>
    public static List<double> Sample(int pairs, Prng prng, TracedPlane uniform, TracedPlane normal, TracedArray histogram, Tracer t)
    {
        var values = new List<double>();
        int outside = 0;
        for (int pair = 0; pair < pairs; pair++)
        {
            double u1 = 1.0 - prng.NextDouble(); // NextDouble is in [0, 1); log needs u1 > 0
            double u2 = prng.NextDouble();
            int quarter = (int)Math.Floor(u2 * 4.0); // which quarter turn the angle falls in, shown as a colour on both planes
            int before = uniform.Add(u1, u2);
            uniform.Group(before, quarter);
            (double z0, double z1) = BoxMuller(u1, u2);
            int after = normal.Add(z0, z1);
            normal.Group(after, quarter);
            foreach (double z in new[] { z0, z1 })
            {
                values.Add(z);
                if (!Count(histogram, z))
                {
                    outside++;
                }
            }
        }
        double total = 0.0;
        foreach (double z in values)
        {
            total += z;
        }
        double mean = total / values.Count;
        double spread = 0.0;
        foreach (double z in values)
        {
            spread += (z - mean) * (z - mean);
        }
        t.Set("samples", values.Count);
        t.Set("mean", mean);
        t.Set("variance", spread / values.Count);
        t.Set("outside the bins", outside);
        return values;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane uniform = t.Plane("uniform pairs", JsonSerializer.SerializeToElement(
            new { x_min = 0, x_max = 1, y_min = 0, y_max = 1, x_label = "u1", y_label = "u2" }));
        TracedPlane normal = t.Plane("normal pairs", JsonSerializer.SerializeToElement(
            new { x_min = -3.5, x_max = 3.5, y_min = -3.5, y_max = 3.5, x_label = "z0", y_label = "z1" }));
        TracedArray histogram = t.Array("histogram", new int[12]);
        Sample(input.GetProperty("pairs").GetInt32(), new Prng(input.GetProperty("seed").GetUInt64()), uniform, normal, histogram, t);
    }
}

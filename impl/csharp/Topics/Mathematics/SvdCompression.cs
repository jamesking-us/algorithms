// Singular value decomposition of a small grey image, and compression by keeping its first k layers.
//
// Any m-by-n matrix A is a sum of rank-one layers sigma * u * v^T, with orthonormal columns u, orthonormal
// rows v and sigma >= 0 in decreasing order. Find them one at a time: power iteration on A^T A gives the
// row pattern v of the strongest layer, A v gives sigma * u, and subtracting the layer (deflation) leaves a
// residual whose strongest layer is the next one. Keeping the first k layers stores k * (m + n + 1)
// numbers instead of m * n, and the error is exactly what the residual still holds.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class SvdCompression
{
    private const int MaxSteps = 500; // power iteration steps allowed per layer
    private const double Settled = 1e-12; // a step that moves the unit vector v by less than this (squared) ends the iteration
    private const double Empty = 1e-20; // a residual holding less than this share of the image's energy is treated as zero
    private static readonly int[] Shown = [1, 2, 4, 8]; // the ranks whose storage and error are spelled out
    private const int Sharp = 3; // field samples along each side of a pixel, so that pixels show as blocks

    /// <summary>Newton's method from above: each step lands nearer the root, until it stops getting smaller.</summary>
    public static double SquareRoot(double x)
    {
        if (x <= 0.0)
        {
            return 0.0;
        }
        double r = x > 1.0 ? x : 1.0;
        while (true)
        {
            double next = 0.5 * (r + x / r);
            if (next >= r)
            {
                return r;
            }
            r = next;
        }
    }

    /// <summary>The number to one decimal place, written the same way in every language.</summary>
    private static string OneDecimal(double value)
    {
        int tenths = (int)(value * 10.0 + 0.5);
        return $"{tenths / 10}.{tenths % 10}";
    }

    /// <summary>The sum of the squares of all entries (the squared Frobenius norm), in reading order.</summary>
    private static double Energy(double[][] a)
    {
        double total = 0.0;
        foreach (double[] row in a)
        {
            foreach (double x in row)
            {
                total += x * x;
            }
        }
        return total;
    }

    private static double SumOfSquares(double[] x)
    {
        double total = 0.0;
        foreach (double value in x)
        {
            total += value * value;
        }
        return total;
    }

    /// <summary>Power iteration on A^T A from the unit vector v. Returns sigma, u, v and the number of steps taken.</summary>
    public static (double Sigma, double[] U, double[] V, int Steps) TopLayer(double[][] a, double[] v)
    {
        int m = a.Length, n = a[0].Length;
        int steps = 0;
        while (steps < MaxSteps)
        {
            steps++;
            var w = new double[m]; // w = A v
            for (int i = 0; i < m; i++)
            {
                for (int j = 0; j < n; j++)
                {
                    w[i] += a[i][j] * v[j];
                }
            }
            var z = new double[n]; // z = A^T w = A^T A v
            for (int j = 0; j < n; j++)
            {
                for (int i = 0; i < m; i++)
                {
                    z[j] += a[i][j] * w[i];
                }
            }
            double length = SquareRoot(SumOfSquares(z));
            if (length == 0.0)
            {
                break;
            }
            double moved = 0.0;
            for (int j = 0; j < n; j++)
            {
                z[j] /= length;
                moved += (z[j] - v[j]) * (z[j] - v[j]);
            }
            v = z;
            if (moved <= Settled)
            {
                break;
            }
        }
        var u = new double[m]; // u = A v / sigma
        for (int i = 0; i < m; i++)
        {
            for (int j = 0; j < n; j++)
            {
                u[i] += a[i][j] * v[j];
            }
        }
        double sigma = SquareRoot(SumOfSquares(u));
        if (sigma > 0.0)
        {
            for (int i = 0; i < m; i++)
            {
                u[i] /= sigma;
            }
        }
        return (sigma, u, v, steps);
    }

    /// <summary>The value rounded to two decimal places, for display.</summary>
    private static double Hundredths(double value)
    {
        int steps = (int)(Math.Abs(value) * 100.0 + 0.5);
        if (steps == 0)
        {
            return 0.0;
        }
        return value < 0.0 ? -steps / 100.0 : steps / 100.0;
    }

    /// <summary>Colour the plane with the matrix, row 0 along the top, each entry a square block.</summary>
    private static void Show(TracedPlane plane, double[][] a, double lo, double hi)
    {
        int m = a.Length, n = a[0].Length;
        plane.SetField(Sharp * n, Sharp * m,
            (x, y) => Hundredths(a[m - 1 - Math.Min(m - 1, (int)(y + 0.5))][Math.Min(n - 1, (int)(x + 0.5))]),
            lo: lo, hi: hi);
    }

    private static double Brightest(double[][] image)
    {
        double brightest = image[0][0];
        foreach (double[] row in image)
        {
            foreach (double x in row)
            {
                brightest = Math.Max(brightest, x);
            }
        }
        return brightest;
    }

    /// <summary>Peel off up to `ranks` layers, showing each, and return their singular values.</summary>
    public static List<double> Compress(double[][] image, int ranks, Prng prng, TracedPlane sumView,
        TracedPlane residualView, TracedGrid table, Tracer t)
    {
        int m = image.Length, n = image[0].Length;
        double[][] residual = image.Select(row => (double[])row.Clone()).ToArray();
        double[][] approx = Enumerable.Range(0, m).Select(_ => new double[n]).ToArray();
        double total = Energy(image);
        double brightest = Brightest(image);
        var sigmas = new List<double>();
        for (int k = 1; k <= ranks; k++)
        {
            var start = new double[n];
            for (int j = 0; j < n; j++)
            {
                start[j] = 2.0 * prng.NextDouble() - 1.0;
            }
            double length = SquareRoot(SumOfSquares(start));
            for (int j = 0; j < n; j++)
            {
                start[j] /= length;
            }
            var (sigma, u, v, steps) = TopLayer(residual, start);
            sigmas.Add(sigma);
            for (int i = 0; i < m; i++)
            {
                for (int j = 0; j < n; j++)
                {
                    double layer = sigma * u[i] * v[j];
                    residual[i][j] -= layer;
                    approx[i][j] += layer;
                }
            }
            Show(sumView, approx, 0.0, brightest);
            Show(residualView, residual, -brightest / 4.0, brightest / 4.0);
            double left = Energy(residual);
            bool done = left <= Empty * total; // nothing left but rounding error
            double error = done ? 0.0 : 100.0 * SquareRoot(left / total);
            int numbers = k * (m + n + 1);
            int row = table.AddRow(k.ToString());
            table.SetReal(row, 0, sigma);
            table.Set(row, 1, steps);
            table.SetReal(row, 2, error);
            table.Set(row, 3, numbers);
            t.Set("rank", k);
            if (Shown.Contains(k))
            {
                t.Note($"Rank {k}: {numbers} numbers instead of {m * n}, error {OneDecimal(error)}%");
            }
            if (done)
            {
                t.Note($"Nothing is left: the image has rank {k}, and {k} layers rebuild it exactly");
                break;
            }
        }
        return sigmas;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        double[][] image;
        if (input.TryGetProperty("image", out JsonElement given))
        {
            image = given.EnumerateArray().Select(row => row.EnumerateArray().Select(x => x.GetDouble()).ToArray())
                .ToArray();
        }
        else // random grey levels
        {
            int levels = input.GetProperty("levels").GetInt32();
            int width = input.GetProperty("width").GetInt32();
            int height = input.GetProperty("height").GetInt32();
            image = new double[height][];
            for (int r = 0; r < height; r++)
            {
                image[r] = new double[width];
                for (int c = 0; c < width; c++)
                {
                    image[r][c] = prng.NextInt(levels);
                }
            }
        }
        int m = image.Length, n = image[0].Length;
        JsonElement spec = JsonSerializer.SerializeToElement(new { x_min = -0.5, x_max = n - 0.5, y_min = -0.5, y_max = m - 0.5 });
        TracedPlane original = t.Plane("image", spec);
        TracedPlane sumView = t.Plane("sum of layers", spec);
        TracedPlane residualView = t.Plane("residual", spec);
        TracedGrid table = t.Table("layers", [], ["sigma", "steps", "error %", "numbers"]);
        double brightest = Brightest(image);
        if (brightest == 0.0)
        {
            t.Note("The image is black all over: there is nothing to compress");
            return;
        }
        Show(original, image, 0.0, brightest);
        t.Note($"The image: {m} rows of {n} grey levels, {m * n} numbers");
        Compress(image, input.GetProperty("ranks").GetInt32(), prng, sumView, residualView, table, t);
    }
}

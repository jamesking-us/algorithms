// Double descent: test error falls, peaks where the model can just fit the training points, then falls again.
//
// Noisy samples of a curve are fitted with the first p Legendre polynomials, for growing p. Each fit is the
// least-squares solution of smallest norm: with fewer features than points that is ordinary least squares,
// with more it is the interpolating fit with the smallest weights. It is found by solving the regularised
// normal equations with a ridge term so small that it only decides between the interpolating fits.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class DoubleDescent
{
    /// <summary>The curve the data are noisy samples of.</summary>
    public static double Target(double x) => Fmath.Sin(3.0 * x);

    /// <summary>The first `count` Legendre polynomials at x, by their three-term recurrence.</summary>
    public static double[] Legendre(double x, int count)
    {
        var values = new List<double> { 1.0, x };
        for (int k = 1; k < count - 1; k++)
        {
            values.Add(((2 * k + 1) * x * values[k] - k * values[k - 1]) / (k + 1));
        }
        return values.Take(count).ToArray();
    }

    /// <summary>Solve a·x = b by Gaussian elimination with partial pivoting. `a` and `b` are
    /// overwritten.</summary>
    public static double[] Solve(double[][] a, double[] b)
    {
        int n = b.Length;
        for (int column = 0; column < n; column++)
        {
            int pivot = column;
            for (int row = column + 1; row < n; row++)
            {
                if (Math.Abs(a[row][column]) > Math.Abs(a[pivot][column]))
                {
                    pivot = row;
                }
            }
            (a[column], a[pivot]) = (a[pivot], a[column]);
            (b[column], b[pivot]) = (b[pivot], b[column]);
            for (int row = column + 1; row < n; row++)
            {
                double factor = a[row][column] / a[column][column];
                for (int k = column; k < n; k++)
                {
                    a[row][k] -= factor * a[column][k];
                }
                b[row] -= factor * b[column];
            }
        }
        double[] x = new double[n];
        for (int row = n - 1; row >= 0; row--)
        {
            double total = b[row];
            for (int k = row + 1; k < n; k++)
            {
                total -= a[row][k] * x[k];
            }
            x[row] = total / a[row][row];
        }
        return x;
    }

    private static double[][] Square(int size)
    {
        double[][] matrix = new double[size][];
        for (int i = 0; i < size; i++)
        {
            matrix[i] = new double[size];
        }
        return matrix;
    }

    /// <summary>The weights w minimising |features·w - ys|² + ridge·|w|².
    /// As the ridge goes to zero this is the least-squares fit of smallest norm. With no more features than
    /// points, solve the p by p system (FᵀF + ridge·I)·w = Fᵀy. With more, solve the n by n system
    /// (F·Fᵀ + ridge·I)·a = y and take w = Fᵀa: the same w, from a smaller and better-behaved system.</summary>
    public static double[] Fit(double[][] features, double[] ys, double ridge)
    {
        int n = ys.Length;
        int p = features[0].Length;
        if (p <= n)
        {
            double[][] small = Square(p);
            double[] right = new double[p];
            for (int i = 0; i < p; i++)
            {
                for (int j = 0; j < p; j++)
                {
                    double sum = 0.0;
                    for (int k = 0; k < n; k++)
                    {
                        sum += features[k][i] * features[k][j];
                    }
                    small[i][j] = sum;
                }
                small[i][i] += ridge;
                double total = 0.0;
                for (int k = 0; k < n; k++)
                {
                    total += features[k][i] * ys[k];
                }
                right[i] = total;
            }
            return Solve(small, right);
        }
        double[][] gram = Square(n);
        for (int i = 0; i < n; i++)
        {
            for (int j = 0; j < n; j++)
            {
                double total = 0.0;
                for (int k = 0; k < p; k++)
                {
                    total += features[i][k] * features[j][k];
                }
                gram[i][j] = total;
            }
            gram[i][i] += ridge;
        }
        double[] a = Solve(gram, (double[])ys.Clone());
        double[] weights = new double[p];
        for (int k = 0; k < p; k++)
        {
            double total = 0.0;
            for (int i = 0; i < n; i++)
            {
                total += features[i][k] * a[i];
            }
            weights[k] = total;
        }
        return weights;
    }

    public static double Predict(double[] weights, double x)
    {
        double[] basis = Legendre(x, weights.Length);
        double total = 0.0;
        for (int k = 0; k < weights.Length; k++)
        {
            total += weights[k] * basis[k];
        }
        return total;
    }

    public static double MeanSquaredError(double[] weights, double[] xs, double[] ys)
    {
        double total = 0.0;
        for (int k = 0; k < xs.Length; k++)
        {
            double gap = Predict(weights, xs[k]) - ys[k];
            total += gap * gap;
        }
        return total / xs.Length;
    }

    /// <summary>An error in thousandths, to the nearest whole one: small errors would otherwise print with an
    /// exponent.</summary>
    private static long Thousandths(double x) => (long)(x * 1000.0 + 0.5);

    private static double Clamp(double value, double low, double high) =>
        value < low ? low : value > high ? high : value;

    public static void Run(JsonElement input, Tracer t)
    {
        int count = input.GetProperty("points").GetInt32();
        double noise = input.GetProperty("noise").GetDouble();
        double ridge = input.GetProperty("ridge").GetDouble();
        int[] sizes = input.GetProperty("sizes").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        // Training points evenly spaced, each a sample of the curve plus noise.
        double[] xs = new double[count];
        double[] ys = new double[count];
        for (int k = 0; k < count; k++)
        {
            double x = count > 1 ? -0.95 + 1.9 * k / (count - 1) : 0.0;
            double bump = prng.NextGaussian();
            xs[k] = x;
            ys[k] = Target(x) + noise * bump;
        }
        // Test points: the curve itself, on a fine grid.
        int grid = input.GetProperty("grid").GetInt32();
        double[] testXs = new double[grid];
        double[] testYs = new double[grid];
        for (int k = 0; k < grid; k++)
        {
            testXs[k] = -1.0 + 2.0 * k / (grid - 1);
            testYs[k] = Target(testXs[k]);
        }

        t.Legend("done", "The true curve");
        t.Legend("target", "The fitted curve");
        TracedPlane plane = t.Plane("data", input.GetProperty("plane"));
        double low = plane.YMin;
        double high = plane.YMax;
        plane.Path("truth", Enumerable.Range(0, grid).Select(k => (testXs[k], testYs[k])), false, "done");
        for (int k = 0; k < count; k++)
        {
            plane.Add(xs[k], Clamp(ys[k], low, high));
        }
        TracedPlot chart = t.Plot("error", ["test", "train"], "features", "mean squared error");
        t.Set("training points", count);

        int worst = 0;
        double worstError = 0.0;
        double lastError = 0.0;
        for (int index = 0; index < sizes.Length; index++)
        {
            int p = sizes[index];
            double[][] features = xs.Select(x => Legendre(x, p)).ToArray();
            double[] weights = Fit(features, ys, ridge);
            double trainError = MeanSquaredError(weights, xs, ys);
            double testError = MeanSquaredError(weights, testXs, testYs);
            t.Set("features", p);
            // A fit that leaves the picture is drawn along its edge.
            plane.Path("fit", testXs.Select(x => (x, Clamp(Predict(weights, x), low, high))), false, "target");
            chart.Add("train", p, trainError);
            chart.Add("test", p, testError);
            if (p == count)
            {
                if (ridge > 1e-6)
                {
                    t.Note($"{p} features for {count} points: the fit could reach every point, but the ridge makes the weights that takes too costly");
                }
                else if (noise == 0.0)
                {
                    t.Note($"{p} features for {count} points: one fit passes through them all, and with no noise in the points it lies on the curve");
                }
                else
                {
                    t.Note($"{p} features for {count} points: the fit must pass through every noisy point, and only one fit can");
                }
            }
            if (index == 0 || testError > worstError)
            {
                worst = p;
                worstError = testError;
            }
            lastError = testError;
        }

        t.Set("worst test error at features", worst);
        t.Set("worst test error x 1000", Thousandths(worstError));
        t.Set("last test error x 1000", Thousandths(lastError));
        if (worstError > 10.0 * lastError && count - 2 <= worst && worst <= count + 2)
        {
            t.Note($"Test error peaks at {worst} features, where the model can only just fit the {count} points, and falls again beyond");
        }
        else
        {
            t.Note($"No peak stands out near {count} features in this sweep");
        }
    }
}

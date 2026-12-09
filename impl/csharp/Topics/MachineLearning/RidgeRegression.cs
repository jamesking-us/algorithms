// Ridge and lasso regression: least squares with a price on large coefficients, fitted for a range of prices.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class RidgeRegression
{
    private const int Samples = 41;

    /// <summary>1, x, x², ..., x^degree: a polynomial in x is a linear model in these.</summary>
    public static double[] Features(double x, int degree)
    {
        var row = new double[degree + 1];
        row[0] = 1.0;
        for (int d = 1; d <= degree; d++)
        {
            row[d] = row[d - 1] * x;
        }
        return row;
    }

    /// <summary>10^exponent by repeated multiplication or division, the same way in every language.</summary>
    public static double PowerOfTen(int exponent)
    {
        double value = 1.0;
        for (int k = 0; k < exponent; k++)
        {
            value *= 10.0;
        }
        for (int k = 0; k < -exponent; k++)
        {
            value /= 10.0;
        }
        return value;
    }

    /// <summary>Solve a·w = b by Gaussian elimination with partial pivoting. a and b are overwritten.</summary>
    public static double[] Solve(double[][] a, double[] b)
    {
        int n = b.Length;
        for (int col = 0; col < n; col++)
        {
            int pivot = col;
            for (int r = col + 1; r < n; r++)
            {
                if (Math.Abs(a[r][col]) > Math.Abs(a[pivot][col]))
                {
                    pivot = r;
                }
            }
            (a[col], a[pivot]) = (a[pivot], a[col]);
            (b[col], b[pivot]) = (b[pivot], b[col]);
            for (int r = col + 1; r < n; r++)
            {
                double factor = a[r][col] / a[col][col];
                for (int c = col; c < n; c++)
                {
                    a[r][c] -= factor * a[col][c];
                }
                b[r] -= factor * b[col];
            }
        }
        var w = new double[n];
        for (int r = n - 1; r >= 0; r--)
        {
            double total = b[r];
            for (int c = r + 1; c < n; c++)
            {
                total -= a[r][c] * w[c];
            }
            w[r] = total / a[r][r];
        }
        return w;
    }

    /// <summary>
    /// Minimise ½·Σ(y - w·row)² + ½·penalty·Σ w_j² (j ≥ 1) exactly, by solving (XᵀX + penalty·I')·w = Xᵀy.
    /// I' is the identity with a 0 for the intercept: the intercept is not shrunk.
    /// </summary>
    public static double[] FitRidge(double[][] rows, List<double> ys, double penalty)
    {
        int size = rows[0].Length;
        double[][] a = Enumerable.Range(0, size).Select(_ => new double[size]).ToArray();
        var b = new double[size];
        for (int j = 0; j < size; j++)
        {
            for (int k = 0; k < size; k++)
            {
                for (int i = 0; i < rows.Length; i++)
                {
                    a[j][k] += rows[i][j] * rows[i][k];
                }
            }
            for (int i = 0; i < rows.Length; i++)
            {
                b[j] += rows[i][j] * ys[i];
            }
            if (j > 0)
            {
                a[j][j] += penalty;
            }
        }
        return Solve(a, b);
    }

    /// <summary>Move value towards zero by amount, stopping at zero.</summary>
    public static double SoftThreshold(double value, double amount)
    {
        if (value > amount)
        {
            return value - amount;
        }
        if (value < -amount)
        {
            return value + amount;
        }
        return 0.0;
    }

    /// <summary>
    /// Minimise ½·Σ(y - w·row)² + penalty·Σ|w_j| (j ≥ 1) by coordinate descent.
    /// Each coordinate in turn is set to its best value with the others held fixed; for the
    /// penalised ones that is the least-squares value pulled towards zero, and exactly zero if it
    /// is small. Sweeps stop when no coefficient moves by more than 1e-12.
    /// </summary>
    public static double[] FitLasso(double[][] rows, List<double> ys, double penalty, int sweeps)
    {
        int size = rows[0].Length;
        var w = new double[size];
        double[] residuals = ys.ToArray();  // what the current coefficients leave unexplained
        for (int sweep = 0; sweep < sweeps; sweep++)
        {
            double largest = 0.0;
            for (int j = 0; j < size; j++)
            {
                // rho: how well column j explains what the other coefficients leave over.
                double rho = 0.0;
                double norm = 0.0;
                for (int i = 0; i < rows.Length; i++)
                {
                    rho += rows[i][j] * (residuals[i] + rows[i][j] * w[j]);
                    norm += rows[i][j] * rows[i][j];
                }
                if (norm == 0.0)
                {
                    continue;
                }
                double updated = j == 0 ? rho / norm : SoftThreshold(rho, penalty) / norm;
                double change = updated - w[j];
                for (int i = 0; i < rows.Length; i++)
                {
                    residuals[i] -= rows[i][j] * change;
                }
                largest = Math.Max(largest, Math.Abs(change));
                w[j] = updated;
            }
            if (largest < 1e-12)
            {
                break;
            }
        }
        return w;
    }

    /// <summary>The polynomial at x, by Horner's rule.</summary>
    public static double Evaluate(double[] w, double x)
    {
        double value = 0.0;
        for (int j = w.Length - 1; j >= 0; j--)
        {
            value = value * x + w[j];
        }
        return value;
    }

    private static List<(double X, double Y)> Curve(TracedPlane plane, double[] w)
    {
        var line = new List<(double X, double Y)>();
        for (int s = 0; s < Samples; s++)
        {
            double x = plane.XMin + (plane.XMax - plane.XMin) * s / (Samples - 1);
            line.Add((x, Evaluate(w, x)));
        }
        return line;
    }

    /// <summary>Fit once for each penalty 10^e, from the smallest. Return the coefficients of every fit.</summary>
    public static List<double[]> RegularisedFits(TracedPlane plane, TracedGrid table, TracedPlot chart, Tracer t,
        List<double> xs, List<double> ys, int degree, string kind, List<int> exponents, int sweeps)
    {
        double[][] rows = xs.Select(x => Features(x, degree)).ToArray();
        var fits = new List<double[]>();
        for (int f = 0; f < exponents.Count; f++)
        {
            double penalty = PowerOfTen(exponents[f]);
            t.Set("lambda", penalty);
            double[] w = kind == "ridge" ? FitRidge(rows, ys, penalty) : FitLasso(rows, ys, penalty, sweeps);
            fits.Add(w);
            for (int j = 0; j <= degree; j++)
            {
                table.SetReal(f, j, w[j]);
            }
            for (int j = 1; j <= degree; j++)
            {
                chart.Add("w" + j, exponents[f], w[j]);
            }
            plane.Path("fit", Curve(plane, w), state: "path");
            double error = 0.0;
            for (int i = 0; i < xs.Count; i++)
            {
                double miss = ys[i] - Evaluate(w, xs[i]);
                error += miss * miss;
            }
            t.Set("training error", error / xs.Count);
        }
        return fits;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("path", "Fit");
        TracedPlane plane = t.Plane("data", input.GetProperty("plane"));
        var xs = new List<double>();
        var ys = new List<double>();
        foreach (JsonElement item in input.GetProperty("points").EnumerateArray())
        {
            plane.Add(item[0].GetDouble(), item[1].GetDouble());
            xs.Add(item[0].GetDouble());
            ys.Add(item[1].GetDouble());
        }
        int degree = input.GetProperty("degree").GetInt32();
        List<int> exponents = input.GetProperty("exponents").EnumerateArray().Select(e => e.GetInt32()).ToList();
        TracedGrid table = t.Table("coefficients", exponents.Select(e => "10^" + e).ToList(),
            Enumerable.Range(0, degree + 1).Select(j => "w" + j).ToList());
        TracedPlot chart = t.Plot("shrinkage", Enumerable.Range(1, degree).Select(j => "w" + j).ToList(),
            "log10 lambda", "coefficient");
        string kind = input.GetProperty("kind").GetString()!;
        t.Set("penalty", kind);
        RegularisedFits(plane, table, chart, t, xs, ys, degree, kind, exponents, input.GetProperty("sweeps").GetInt32());
    }
}

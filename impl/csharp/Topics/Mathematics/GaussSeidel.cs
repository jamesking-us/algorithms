// Jacobi and Gauss-Seidel iteration: solve Ax = b by solving each equation for its own unknown, over and over.
//
// Equation i gives x_i = (b_i − Σ_(j≠i) a_ij·x_j) / a_ii. Jacobi computes every new x_i from the previous
// sweep's values; Gauss-Seidel uses each new value as soon as it has it, so later equations in the same
// sweep already see it. Both converge when the matrix is strictly diagonally dominant, and Gauss-Seidel
// also whenever it is symmetric positive definite; Gauss-Seidel is usually about twice as fast.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class GaussSeidel
{
    private const int Jacobi = 0; // the columns of the table of unknowns
    private const int Seidel = 1;
    private static readonly string[] Names = ["Jacobi", "Gauss-Seidel"];

    /// <summary>The largest |b_i − (Ax)_i|: how far x is from satisfying the worst of the equations.</summary>
    public static double Residual(double[][] a, double[] b, double[] x)
    {
        double worst = 0.0;
        for (int i = 0; i < b.Length; i++)
        {
            double total = b[i];
            for (int j = 0; j < b.Length; j++)
            {
                total -= a[i][j] * x[j];
            }
            worst = Math.Max(worst, Math.Abs(total));
        }
        return worst;
    }

    /// <summary>One Jacobi sweep: every new value is computed from the old ones, and only then are they all written.</summary>
    public static double[] JacobiSweep(double[][] a, double[] b, TracedGrid x)
    {
        int n = b.Length;
        var next = new double[n];
        for (int i = 0; i < n; i++)
        {
            double total = b[i];
            for (int j = 0; j < n; j++)
            {
                if (j != i)
                {
                    double known = x.GetReal(j, Jacobi); // last sweep's value, even if x_j has a new one already
                    total -= a[i][j] * known;
                }
            }
            next[i] = total / a[i][i];
        }
        for (int i = 0; i < n; i++)
        {
            x.SetReal(i, Jacobi, next[i]);
        }
        return next;
    }

    /// <summary>One Gauss-Seidel sweep: each new value is written at once, and the equations after it use it.</summary>
    public static double[] GaussSeidelSweep(double[][] a, double[] b, TracedGrid x, TracedPlane? plane)
    {
        int n = b.Length;
        var next = new double[n];
        for (int i = 0; i < n; i++)
        {
            double total = b[i];
            for (int j = 0; j < n; j++)
            {
                if (j != i)
                {
                    double known = x.GetReal(j, Seidel); // the newest value of x_j
                    total -= a[i][j] * known;
                }
            }
            next[i] = total / a[i][i];
            x.SetReal(i, Seidel, next[i]);
            plane?.Extend("Gauss-Seidel", x.RealValue(0, Seidel), x.RealValue(1, Seidel)); // one unknown changes at a time: a step parallel to an axis
        }
        return next;
    }

    /// <summary>
    /// Run both methods side by side from the values in x, until each satisfies every equation to within
    /// tolerance or maxIterations sweeps have been made. Return the sweeps each needed, or −1 if it did not converge.
    /// </summary>
    public static int[] Iterate(double[][] a, double[] b, TracedGrid x, TracedPlot chart, TracedPlane? plane,
        double tolerance, int maxIterations, Tracer t)
    {
        int n = b.Length;
        double[][] values = [new double[n], new double[n]];
        foreach (int method in new[] { Jacobi, Seidel })
        {
            for (int i = 0; i < n; i++)
            {
                values[method][i] = x.RealValue(i, method);
            }
        }
        bool[] running = [true, true];
        int[] sweeps = [-1, -1];
        foreach (int method in new[] { Jacobi, Seidel })
        {
            chart.Add(Names[method], 0, Residual(a, b, values[method]));
        }
        for (int k = 1; k <= maxIterations; k++)
        {
            t.Set("iteration", k);
            foreach (int method in new[] { Jacobi, Seidel })
            {
                if (!running[method])
                {
                    continue;
                }
                if (method == Jacobi)
                {
                    values[method] = JacobiSweep(a, b, x);
                    plane?.Extend("Jacobi", values[method][0], values[method][1]); // every unknown changes at once: a diagonal step
                }
                else
                {
                    values[method] = GaussSeidelSweep(a, b, x, plane);
                }
                double error = Residual(a, b, values[method]);
                chart.Add(Names[method], k, error);
                if (error <= tolerance)
                {
                    running[method] = false;
                    sweeps[method] = k;
                    for (int i = 0; i < n; i++)
                    {
                        x.Mark(i, method, "done");
                    }
                    t.Note($"{Names[method]} satisfies every equation to within the tolerance after {k} sweeps");
                }
            }
            if (!running[Jacobi] && !running[Seidel])
            {
                return sweeps;
            }
        }
        foreach (int method in new[] { Jacobi, Seidel })
        {
            if (running[method])
            {
                for (int i = 0; i < n; i++)
                {
                    x.Mark(i, method, "rejected");
                }
                t.Note($"{Names[method]} has not converged after {maxIterations} sweeps");
            }
        }
        return sweeps;
    }

    /// <summary>The two ends, at the edges of the plane, of the line a·x + b·y = rhs that equation row describes.</summary>
    public static List<(double X, double Y)> EquationLine(double[] row, double rhs, TracedPlane plane)
    {
        if (Math.Abs(row[1]) >= Math.Abs(row[0]))
        {
            return [(plane.XMin, (rhs - row[0] * plane.XMin) / row[1]), (plane.XMax, (rhs - row[0] * plane.XMax) / row[1])];
        }
        return [((rhs - row[1] * plane.YMin) / row[0], plane.YMin), ((rhs - row[1] * plane.YMax) / row[0], plane.YMax)];
    }

    public static void Run(JsonElement input, Tracer t)
    {
        JsonElement matrix = input.GetProperty("matrix");
        JsonElement rhs = input.GetProperty("b");
        int n = rhs.GetArrayLength();
        var a = new double[n][];
        var b = new double[n];
        var rows = new double[n][];
        for (int i = 0; i < n; i++)
        {
            a[i] = new double[n];
            rows[i] = new double[n + 1];
            for (int j = 0; j < n; j++)
            {
                a[i][j] = matrix[i][j].GetDouble();
                rows[i][j] = a[i][j];
            }
            b[i] = rhs[i].GetDouble();
            rows[i][n] = b[i];
        }
        string[] unknowns = Enumerable.Range(1, n).Select(i => $"x{i}").ToArray();
        string[] rowLabels = Enumerable.Range(1, n).Select(i => $"{i}").ToArray();
        string[] colLabels = [.. unknowns, "b"];
        t.Grid("equations", JsonSerializer.SerializeToElement(new { values = rows, row_labels = rowLabels, col_labels = colLabels }));
        TracedGrid x = t.Table("x", unknowns, Names);
        TracedPlot chart = t.Plot("residual", Names, "sweep", "largest residual");
        JsonElement start = input.GetProperty("start");
        TracedPlane? plane = null;
        if (n == 2 && input.TryGetProperty("plane", out JsonElement bounds))
        {
            t.Legend("frontier", "Jacobi");
            t.Legend("path", "Gauss-Seidel");
            plane = t.Plane("iterates", bounds);
            for (int i = 0; i < n; i++)
            {
                plane.Path($"equation {i + 1}", EquationLine(a[i], b[i], plane));
            }
            plane.Path("Jacobi", [(start[0].GetDouble(), start[1].GetDouble())], state: "frontier");
            plane.Path("Gauss-Seidel", [(start[0].GetDouble(), start[1].GetDouble())], state: "path");
        }
        for (int i = 0; i < n; i++)
        {
            foreach (int method in new[] { Jacobi, Seidel })
            {
                x.SetReal(i, method, start[i].GetDouble());
            }
        }
        Iterate(a, b, x, chart, plane, input.GetProperty("tolerance").GetDouble(), input.GetProperty("max_iterations").GetInt32(), t);
    }
}

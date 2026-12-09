// Conjugate gradient: solve A·x = b for a symmetric positive definite A, raced against steepest descent.
//
// Solving A·x = b is the same as minimising f(x) = ½·xᵀ·A·x − bᵀ·x: its gradient is A·x − b, so
// the residual r = b − A·x points straight downhill and is zero exactly at the solution.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class ConjugateGradient
{
    /// <summary>The matrix-vector product A·v.</summary>
    public static double[] Times(double[][] a, double[] v) =>
        [a[0][0] * v[0] + a[0][1] * v[1], a[1][0] * v[0] + a[1][1] * v[1]];

    public static double Dot(double[] u, double[] v) => u[0] * v[0] + u[1] * v[1];

    /// <summary>f(x) = ½·xᵀ·A·x − bᵀ·x, the bowl both methods go down.</summary>
    public static double Energy(double[][] a, double[] b, double x, double y)
    {
        double[] v = [x, y];
        return 0.5 * Dot(v, Times(a, v)) - Dot(b, v);
    }

    /// <summary>r = b − A·x: how far A·x is from b, and the downhill direction.</summary>
    public static double[] Residual(double[][] a, double[] b, double[] x)
    {
        double[] ax = Times(a, x);
        return [b[0] - ax[0], b[1] - ax[1]];
    }

    private static void Show(TracedGrid vectors, int row, double[] v)
    {
        vectors.SetReal(row, 0, v[0]);
        vectors.SetReal(row, 1, v[1]);
    }

    /// <summary>Run both methods from the same start, one step each in turn, until the residual is below the tolerance.</summary>
    public static void Race(TracedPlane plane, TracedGrid vectors, TracedPlot chart, Tracer t, double[][] a, double[] b,
        double[] start, double tolerance, int maxSteps)
    {
        double limit = tolerance * tolerance; // compare squared lengths, so no square root is needed

        // Conjugate gradient: the first direction is the residual itself.
        double[] x = [.. start];
        double[] r = Residual(a, b, x);
        double[] p = [.. r];
        double rr = Dot(r, r);
        Show(vectors, 0, x);
        Show(vectors, 1, r);
        Show(vectors, 2, p);
        int cg = plane.Add(x[0], x[1], label: "conjugate gradient");
        plane.Path("conjugate gradient trail", [(x[0], x[1])], state: "tree");
        chart.Add("conjugate gradient", 0, rr);

        // Steepest descent: always along the residual, as far as the bowl keeps going down.
        double[] sdX = [.. start];
        double[] sdR = Residual(a, b, sdX);
        double sdRr = Dot(sdR, sdR);
        int sd = plane.Add(sdX[0], sdX[1], label: "steepest descent");
        plane.Path("steepest descent trail", [(sdX[0], sdX[1])], state: "active");
        chart.Add("steepest descent", 0, sdRr);

        bool cgRunning = rr >= limit;
        bool sdRunning = sdRr >= limit;
        for (int step = 1; step <= maxSteps; step++)
        {
            if (!cgRunning && !sdRunning)
            {
                break;
            }
            t.Set("step", step);
            if (cgRunning)
            {
                double[] ap = Times(a, p);
                // Go along p to the lowest point of the bowl on that line.
                double alpha = rr / Dot(p, ap);
                t.Set("alpha", alpha);
                plane.Path("direction", [(x[0], x[1]), (x[0] + alpha * p[0], x[1] + alpha * p[1])], state: "frontier");
                x = [x[0] + alpha * p[0], x[1] + alpha * p[1]];
                r = [r[0] - alpha * ap[0], r[1] - alpha * ap[1]];
                Show(vectors, 0, x);
                Show(vectors, 1, r);
                plane.Move(cg, x[0], x[1]);
                plane.Extend("conjugate gradient trail", x[0], x[1]);
                double rrNext = Dot(r, r);
                chart.Add("conjugate gradient", step, rrNext);
                if (rrNext < limit)
                {
                    cgRunning = false;
                    plane.Mark(cg, "done");
                    plane.Path("direction", []);
                    t.Set("conjugate gradient solved after", step);
                }
                else
                {
                    // The next direction: the new residual plus a share of the old direction, chosen so that
                    // the two are conjugate (pᵀ·A·p_next = 0) and no later step undoes the progress made along p.
                    double beta = rrNext / rr;
                    t.Set("beta", beta);
                    p = [r[0] + beta * p[0], r[1] + beta * p[1]];
                    Show(vectors, 2, p);
                    rr = rrNext;
                }
            }
            if (sdRunning)
            {
                double[] ar = Times(a, sdR);
                double alpha = sdRr / Dot(sdR, ar);
                sdX = [sdX[0] + alpha * sdR[0], sdX[1] + alpha * sdR[1]];
                sdR = [sdR[0] - alpha * ar[0], sdR[1] - alpha * ar[1]];
                sdRr = Dot(sdR, sdR);
                plane.Move(sd, sdX[0], sdX[1]);
                plane.Extend("steepest descent trail", sdX[0], sdX[1]);
                chart.Add("steepest descent", step, sdRr);
                if (sdRr < limit)
                {
                    sdRunning = false;
                    plane.Mark(sd, "done");
                    t.Set("steepest descent solved after", step);
                }
            }
        }

        if (cgRunning || sdRunning)
        {
            t.Note($"Reached the steps limit, {maxSteps}");
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        double[][] a = input.GetProperty("matrix").EnumerateArray()
            .Select(row => row.EnumerateArray().Select(v => v.GetDouble()).ToArray()).ToArray();
        double[] b = input.GetProperty("rhs").EnumerateArray().Select(v => v.GetDouble()).ToArray();
        TracedPlane plane = t.Plane("landscape", input.GetProperty("plane"));
        plane.SetField(41, 41, (x, y) => Energy(a, b, x, y));
        // The exact answer, by Cramer's rule, so the reader can see where both walks are going.
        double det = a[0][0] * a[1][1] - a[0][1] * a[1][0];
        int answer = plane.Add((b[0] * a[1][1] - a[0][1] * b[1]) / det, (a[0][0] * b[1] - b[0] * a[1][0]) / det,
            label: "solution", shape: "diamond");
        plane.Mark(answer, "target");
        t.Legend("frontier", "Search direction");
        t.Legend("tree", "Conjugate gradient");
        t.Legend("active", "Steepest descent");
        t.Note("Solving A·x = b is going down the bowl ½·xᵀAx − bᵀx; the residual b − A·x points downhill");
        TracedGrid vectors = t.Table("conjugate gradient", ["x", "residual r", "direction p"], ["1", "2"]);
        TracedPlot chart = t.Plot("residual", ["conjugate gradient", "steepest descent"], "step",
            "squared length of the residual");
        double[] start = input.GetProperty("start").EnumerateArray().Select(v => v.GetDouble()).ToArray();
        Race(plane, vectors, chart, t, a, b, start, input.GetProperty("tolerance").GetDouble(),
            input.GetProperty("max_steps").GetInt32());
    }
}

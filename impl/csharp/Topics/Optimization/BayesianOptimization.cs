// Bayesian optimization: look for the highest point of a function that is expensive to evaluate. Fit a
// Gaussian process to the points tried so far, which gives a mean and an uncertainty everywhere; evaluate
// next where mean plus a multiple of the uncertainty is highest; repeat.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class BayesianOptimization
{
    /// <summary>
    /// Newton's method, written out so that every language computes the same digits: start above the root
    /// and step down until the steps stop getting smaller.
    /// </summary>
    public static double SquareRoot(double x)
    {
        if (x <= 0.0)
        {
            return 0.0;
        }
        double root = x > 1.0 ? x : 1.0;
        while (true)
        {
            double closer = 0.5 * (root + x / root);
            if (closer >= root)
            {
                return root;
            }
            root = closer;
        }
    }

    /// <summary>The function being optimised: a sum of bell-shaped bumps, each given as centre, width and height.</summary>
    public static double Objective(IReadOnlyList<double[]> bumps, double x)
    {
        double total = 0.0;
        foreach (double[] bump in bumps)
        {
            double z = (x - bump[0]) / bump[1];
            total += bump[2] * Fmath.Exp(-z * z);
        }
        return total;
    }

    /// <summary>
    /// How strongly the values at two points are expected to agree: signal^2 when they coincide, falling
    /// off with distance on the scale of `length`.
    /// </summary>
    public static double Kernel(double a, double b, double length, double signal)
    {
        double d = (a - b) / length;
        return signal * signal * Fmath.Exp(-0.5 * d * d);
    }

    /// <summary>The lower triangle L with L times its transpose equal to a symmetric positive definite matrix.</summary>
    public static double[][] Cholesky(double[][] matrix)
    {
        int n = matrix.Length;
        double[][] lower = new double[n][];
        for (int i = 0; i < n; i++)
        {
            lower[i] = new double[n];
            for (int j = 0; j <= i; j++)
            {
                double total = matrix[i][j];
                for (int k = 0; k < j; k++)
                {
                    total -= lower[i][k] * lower[j][k];
                }
                if (i == j)
                {
                    lower[i][j] = SquareRoot(total);
                }
                else
                {
                    lower[i][j] = total / lower[j][j];
                }
            }
        }
        return lower;
    }

    /// <summary>Solve L y = b from the top row down.</summary>
    public static double[] SolveLower(double[][] lower, IReadOnlyList<double> b)
    {
        double[] y = new double[b.Count];
        for (int i = 0; i < b.Count; i++)
        {
            double total = b[i];
            for (int k = 0; k < i; k++)
            {
                total -= lower[i][k] * y[k];
            }
            y[i] = total / lower[i][i];
        }
        return y;
    }

    /// <summary>Solve L^T x = y from the bottom row up.</summary>
    public static double[] SolveUpper(double[][] lower, IReadOnlyList<double> y)
    {
        int n = y.Count;
        double[] x = new double[n];
        for (int i = n - 1; i >= 0; i--)
        {
            double total = y[i];
            for (int k = i + 1; k < n; k++)
            {
                total -= lower[k][i] * x[k];
            }
            x[i] = total / lower[i][i];
        }
        return x;
    }

    /// <summary>
    /// A Gaussian process fitted to the evaluations so far: a cheap stand-in for the expensive function
    /// that says, for any x, what the value probably is and how unsure that guess is.
    /// </summary>
    public sealed class Surrogate
    {
        private readonly double[] _xs;
        private readonly double _length;
        private readonly double _signal;
        private readonly double[][] _lower;
        private readonly double[] _weights;

        public Surrogate(IReadOnlyList<double> xs, IReadOnlyList<double> ys, double length, double signal,
            double jitter)
        {
            _xs = [.. xs];
            _length = length;
            _signal = signal;
            int n = xs.Count;
            double[][] matrix = new double[n][];
            for (int i = 0; i < n; i++)
            {
                matrix[i] = new double[n];
                for (int j = 0; j < n; j++)
                {
                    matrix[i][j] = Kernel(xs[i], xs[j], length, signal);
                }
            }
            for (int i = 0; i < n; i++)
            {
                matrix[i][i] += jitter; // keeps the matrix safely positive definite
            }
            _lower = Cholesky(matrix);
            _weights = SolveUpper(_lower, SolveLower(_lower, ys)); // K^-1 y
        }

        /// <summary>The mean and the standard deviation of the value at x, given the evaluations.</summary>
        public (double Mean, double Deviation) Predict(double x)
        {
            double[] near = new double[_xs.Length];
            for (int i = 0; i < near.Length; i++)
            {
                near[i] = Kernel(x, _xs[i], _length, _signal);
            }
            double mean = 0.0;
            for (int i = 0; i < near.Length; i++)
            {
                mean += near[i] * _weights[i];
            }
            double[] v = SolveLower(_lower, near);
            double variance = _signal * _signal;
            foreach (double value in v)
            {
                variance -= value * value;
            }
            return (mean, SquareRoot(variance));
        }
    }

    /// <summary>A number to two decimal places.</summary>
    private static string TwoPlaces(double value)
    {
        int hundredths = value >= 0.0 ? (int)(value * 100.0 + 0.5) : (int)(-value * 100.0 + 0.5);
        string sign = value < 0.0 && hundredths > 0 ? "-" : "";
        return $"{sign}{hundredths / 100}.{hundredths / 10 % 10}{hundredths % 10}";
    }

    /// <summary>The evaluations paid for so far, and the best of them.</summary>
    private sealed class Search(IReadOnlyList<double[]> bumps, double[] candidates, TracedPlane plane, Tracer t)
    {
        private readonly TracedPlot _chart = t.Plot("progress", ["best value found"], "evaluations", "value");
        private int _bestPoint = -1;

        public bool[] Tried { get; } = new bool[candidates.Length];
        public List<double> Xs { get; } = [];
        public List<double> Ys { get; } = [];
        public double BestX { get; private set; }
        public double BestY { get; private set; }

        /// <summary>Pay for one evaluation of the function, at candidate k.</summary>
        public void Evaluate(int k)
        {
            double value = Objective(bumps, candidates[k]);
            Tried[k] = true;
            Xs.Add(candidates[k]);
            Ys.Add(value);
            int point = plane.Add(candidates[k], value);
            plane.Probe(point);
            plane.Mark(point, "done");
            if (_bestPoint == -1 || value > BestY)
            {
                if (_bestPoint != -1)
                {
                    plane.Mark(_bestPoint, "done");
                }
                plane.Mark(point, "target");
                _bestPoint = point;
                BestX = candidates[k];
                BestY = value;
            }
            t.Set("evaluations", Xs.Count);
            _chart.Add("best value found", Xs.Count, BestY);
        }
    }

    /// <summary>
    /// Evaluate the candidates in `startAt`, then choose each next one by the upper confidence bound, up to
    /// `evaluations` in all. Candidates are `grid` evenly spaced values of x across the plane. Returns the
    /// best x found, its value and the number of evaluations made.
    /// </summary>
    public static (double X, double Y, int Evaluations) Optimize(IReadOnlyList<double[]> bumps,
        IReadOnlyList<int> startAt, int grid, int evaluations, double length, double signal, double jitter,
        double exploration, TracedPlane plane, Tracer t)
    {
        double[] candidates = new double[grid];
        var hidden = new List<(double X, double Y)>();
        for (int k = 0; k < grid; k++)
        {
            candidates[k] = plane.XMin + (plane.XMax - plane.XMin) * k / (grid - 1);
            hidden.Add((candidates[k], Objective(bumps, candidates[k])));
        }
        plane.Path("hidden function", hidden, false, "rejected");
        var search = new Search(bumps, candidates, plane, t);
        foreach (int k in startAt)
        {
            search.Evaluate(k);
        }
        while (search.Xs.Count < evaluations && search.Xs.Count < grid)
        {
            var surrogate = new Surrogate(search.Xs, search.Ys, length, signal, jitter);
            var meanLine = new List<(double X, double Y)>();
            var upperLine = new List<(double X, double Y)>();
            var lowerLine = new List<(double X, double Y)>();
            int choice = -1;
            double choiceBound = 0.0;
            for (int k = 0; k < grid; k++)
            {
                (double mean, double deviation) = surrogate.Predict(candidates[k]);
                double bound = mean + exploration * deviation;
                meanLine.Add((candidates[k], mean));
                upperLine.Add((candidates[k], bound));
                lowerLine.Add((candidates[k], mean - exploration * deviation));
                if (!search.Tried[k] && (choice == -1 || bound > choiceBound))
                {
                    choice = k;
                    choiceBound = bound;
                }
            }
            plane.Path("mean", meanLine, false, "path");
            plane.Path("upper bound", upperLine, false, "visited");
            plane.Path("lower bound", lowerLine, false, "visited");
            search.Evaluate(choice);
        }
        return (search.BestX, search.BestY, search.Xs.Count);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("rejected", "Hidden function");
        t.Legend("path", "Surrogate mean");
        t.Legend("visited", "Mean plus and minus the weighted uncertainty");
        t.Legend("done", "Evaluated");
        t.Legend("target", "Best so far");
        TracedPlane plane = t.Plane("search", input.GetProperty("plane"));
        List<double[]> bumps = input.GetProperty("bumps").EnumerateArray()
            .Select(bump => bump.EnumerateArray().Select(value => value.GetDouble()).ToArray()).ToList();
        List<int> startAt = input.GetProperty("start_at").EnumerateArray().Select(k => k.GetInt32()).ToList();
        int grid = input.GetProperty("grid").GetInt32();
        (double bestX, double bestY, int used) = Optimize(bumps, startAt, grid,
            input.GetProperty("evaluations").GetInt32(), input.GetProperty("length").GetDouble(),
            input.GetProperty("signal").GetDouble(), input.GetProperty("jitter").GetDouble(),
            input.GetProperty("exploration").GetDouble(), plane, t);
        // For the note only: the true best candidate, by evaluating all of them, which the search cannot afford.
        double topX = plane.XMin;
        double topY = Objective(bumps, topX);
        for (int k = 1; k < grid; k++)
        {
            double x = plane.XMin + (plane.XMax - plane.XMin) * k / (grid - 1);
            if (Objective(bumps, x) > topY)
            {
                topX = x;
                topY = Objective(bumps, x);
            }
        }
        t.Note($"Best found in {used} evaluations: f({TwoPlaces(bestX)}) = {TwoPlaces(bestY)}. "
            + $"The highest of all {grid} candidates is f({TwoPlaces(topX)}) = {TwoPlaces(topY)}");
    }
}

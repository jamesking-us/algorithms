// k-fold cross-validation: estimate how well a model will do on new data, using only the data you have.
//
// The points are dealt into k folds. Each fold in turn is held out: the model is fitted to the other k - 1 folds and
// its error measured on the fold it never saw. The k errors are averaged. Here this chooses a polynomial's degree,
// and the choice is then checked against points held back from the start. A second mode shows leakage: choosing
// features with all the data before splitting it lets the held-out folds influence the model they are meant to test.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class CrossValidation
{
    /// <summary>Added to the diagonal so a fit with fewer points than coefficients still has one answer.</summary>
    public const double Ridge = 1e-6;

    /// <summary>A fitted curve is drawn through this many points.</summary>
    public const int Curve = 41;

    /// <summary>Gaussian elimination with partial pivoting (the first of equal pivots wins).</summary>
    public static double[] Solve(double[][] matrix, double[] right)
    {
        int n = right.Length;
        var a = new double[n][];
        for (int r = 0; r < n; r++)
        {
            a[r] = [.. matrix[r], right[r]];
        }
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
            for (int r = col + 1; r < n; r++)
            {
                double factor = a[r][col] / a[col][col];
                for (int c = col; c <= n; c++)
                {
                    a[r][c] -= factor * a[col][c];
                }
            }
        }
        var solution = new double[n];
        for (int r = n - 1; r >= 0; r--)
        {
            double total = a[r][n];
            for (int c = r + 1; c < n; c++)
            {
                total -= a[r][c] * solution[c];
            }
            solution[r] = total / a[r][r];
        }
        return solution;
    }

    /// <summary>The coefficients minimising the squared error, from the normal equations (XᵀX + ridge·I) w =
    /// Xᵀy.</summary>
    public static double[] LeastSquares(List<double[]> rows, List<double> targets)
    {
        int size = rows[0].Length;
        var matrix = new double[size][];
        for (int i = 0; i < size; i++)
        {
            matrix[i] = new double[size];
        }
        var right = new double[size];
        for (int k = 0; k < rows.Count; k++)
        {
            for (int i = 0; i < size; i++)
            {
                right[i] += rows[k][i] * targets[k];
                for (int j = 0; j < size; j++)
                {
                    matrix[i][j] += rows[k][i] * rows[k][j];
                }
            }
        }
        for (int i = 0; i < size; i++)
        {
            matrix[i][i] += Ridge;
        }
        return Solve(matrix, right);
    }

    public static double[] Powers(double x, int degree)
    {
        var row = new double[degree + 1];
        row[0] = 1.0;
        for (int d = 1; d <= degree; d++)
        {
            row[d] = row[d - 1] * x;
        }
        return row;
    }

    /// <summary>Horner's rule.</summary>
    public static double Evaluate(double[] coefficients, double x)
    {
        double total = 0.0;
        for (int k = coefficients.Length - 1; k >= 0; k--)
        {
            total = total * x + coefficients[k];
        }
        return total;
    }

    public static double SquareError(double[] coefficients, List<double> xs, List<double> ys, List<int> members)
    {
        double total = 0.0;
        foreach (int k in members)
        {
            double miss = Evaluate(coefficients, xs[k]) - ys[k];
            total += miss * miss;
        }
        return total / members.Count;
    }

    public static double[] Fit(List<double> xs, List<double> ys, List<int> members, int degree) =>
        LeastSquares(members.Select(k => Powers(xs[k], degree)).ToList(), members.Select(k => ys[k]).ToList());

    /// <summary>Shuffle the points, then deal them round the folds like cards: fold[k] is point k's fold.</summary>
    public static int[] Deal(Prng prng, int count, int folds)
    {
        var order = Enumerable.Range(0, count).ToList();
        prng.Shuffle(order);
        var fold = new int[count];
        for (int position = 0; position < count; position++)
        {
            fold[order[position]] = position % folds;
        }
        return fold;
    }

    /// <summary>The fitted polynomial across the plane, clipped to its height so a wild fit stays on the
    /// picture.</summary>
    public static List<(double X, double Y)> CurveOf(double[] coefficients, TracedPlane plane)
    {
        var line = new List<(double X, double Y)>();
        for (int s = 0; s < Curve; s++)
        {
            double x = plane.XMin + (plane.XMax - plane.XMin) * s / (Curve - 1);
            double y = Evaluate(coefficients, x);
            line.Add((x, y < plane.YMin ? plane.YMin : (y > plane.YMax ? plane.YMax : y)));
        }
        return line;
    }

    private static List<int> Members(List<int> training, int[] fold, int f, bool inside) =>
        training.Where(k => (fold[k] == f) == inside).ToList();

    public static void ChooseDegree(JsonElement input, Tracer t)
    {
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        int count = input.GetProperty("points").GetInt32();
        int testCount = input.GetProperty("test").GetInt32();
        double noise = input.GetProperty("noise").GetDouble();
        var xs = new List<double>();
        var ys = new List<double>();
        for (int n = 0; n < count + testCount; n++)
        {
            double x = prng.NextDouble() * 2.0 - 1.0;
            xs.Add(x);
            double wobble = prng.NextGaussian();
            ys.Add(Fmath.Sin(3.0 * x) + noise * wobble);
        }
        var training = Enumerable.Range(0, count).ToList();
        var test = Enumerable.Range(count, testCount).ToList();
        int folds = input.GetProperty("folds").GetInt32();
        int repeats = input.GetProperty("repeats").GetInt32();
        int degrees = input.GetProperty("degrees").GetInt32();
        bool detailed = repeats == 1 && folds <= 5;
        t.Legend("active", "Held-out fold");
        t.Legend("done", "Chosen degree");
        t.Legend("target", "Lowest test error");

        TracedPlane plane = t.Plane("data", input.GetProperty("plane"));
        var dots = new List<int>();
        foreach (int k in training)
        {
            dots.Add(plane.Add(xs[k], ys[k]));
        }
        foreach (int k in test)
        {
            int point = plane.Add(xs[k], ys[k], null, "diamond");
            plane.Mark(point, "visited");
        }
        var shuffles = new List<int[]>();
        for (int r = 0; r < repeats; r++)
        {
            shuffles.Add(Deal(prng, count, folds));
        }
        foreach (int k in training)
        {
            plane.Group(dots[k], shuffles[0][k]);
        }
        TracedGrid table = t.Table("errors", Enumerable.Range(0, degrees + 1).Select(d => $"degree {d}").ToList(),
            ["training", "validation", "test"]);
        List<string> names = ["training", "test", .. Enumerable.Range(0, repeats).Select(r => repeats > 1 ? $"validation {r + 1}" : "validation")];
        TracedPlot chart = t.Plot("mean squared error", names, "degree", "mean squared error", logY: true);
        t.Set("folds", folds);

        var validation = new List<double>();
        var testErrors = new List<double>();
        for (int degree = 0; degree <= degrees; degree++)
        {
            double[] everything = Fit(xs, ys, training, degree);
            plane.Path("fit on all points", CurveOf(everything, plane), false, "path");
            double total = 0.0;
            for (int r = 0; r < repeats; r++)
            {
                double foldTotal = 0.0;
                for (int f = 0; f < folds; f++)
                {
                    List<int> held = Members(training, shuffles[r], f, true);
                    List<int> kept = Members(training, shuffles[r], f, false);
                    double[] coefficients = Fit(xs, ys, kept, degree);
                    double error = SquareError(coefficients, xs, ys, held);
                    foldTotal += error;
                    if (detailed)
                    {
                        plane.MarkAll(held.Select(k => dots[k]), "active");
                        plane.Path("fit without the fold", CurveOf(coefficients, plane), false, "frontier");
                        t.Set("fold error", error);
                        plane.MarkAll(held.Select(k => dots[k]), "idle");
                    }
                }
                chart.Add(names[2 + r], degree, foldTotal / folds);
                total += foldTotal / folds;
            }
            validation.Add(total / repeats);
            testErrors.Add(SquareError(everything, xs, ys, test));
            double trainingError = SquareError(everything, xs, ys, training);
            table.SetReal(degree, 0, trainingError);
            table.SetReal(degree, 1, validation[degree]);
            table.SetReal(degree, 2, testErrors[degree]);
            chart.Add("training", degree, trainingError);
            chart.Add("test", degree, testErrors[degree]);
        }

        int chosen = 0;
        int best = 0;
        for (int degree = 1; degree <= degrees; degree++)
        {
            if (validation[degree] < validation[chosen])
            {
                chosen = degree;
            }
            if (testErrors[degree] < testErrors[best])
            {
                best = degree;
            }
        }
        table.Mark(chosen, 1, "done");
        table.Mark(best, 2, "target");
        plane.Path("fit on all points", CurveOf(Fit(xs, ys, training, chosen), plane), false, "path");
        t.Set("chosen degree", chosen);
        if (chosen == best)
        {
            t.Note($"Cross-validation picks degree {chosen}, which is also the degree with the lowest error on the {test.Count} held-back points");
        }
        else
        {
            t.Note($"Cross-validation picks degree {chosen}; on the {test.Count} held-back points degree {best} would have done best");
        }
        if (folds == count)
        {
            t.Note("Leave-one-out: every model is fitted to all points but one, so the estimate is nearly free of the pessimism of smaller training sets, and no shuffle can change it");
        }
        else if (repeats > 1)
        {
            t.Note($"With {folds} folds each model sees only {count - count / folds} of the {count} points, and each shuffle of the same points gives a different validation curve");
        }
    }

    /// <summary>Newton's method for the square root: the same steps in every language.</summary>
    public static double SquareRoot(double x)
    {
        if (x <= 0.0)
        {
            return 0.0;
        }
        double guess = x > 1.0 ? x : 1.0;
        for (int n = 0; n < 80; n++)
        {
            double better = 0.5 * (guess + x / guess);
            if (better >= guess)
            {
                break;
            }
            guess = better;
        }
        return guess;
    }

    /// <summary>Pearson's correlation over the listed rows.</summary>
    public static double Correlation(double[] xs, double[] ys, List<int> members)
    {
        double meanX = 0.0;
        double meanY = 0.0;
        foreach (int k in members)
        {
            meanX += xs[k];
            meanY += ys[k];
        }
        meanX /= members.Count;
        meanY /= members.Count;
        double cross = 0.0;
        double squareX = 0.0;
        double squareY = 0.0;
        foreach (int k in members)
        {
            cross += (xs[k] - meanX) * (ys[k] - meanY);
            squareX += (xs[k] - meanX) * (xs[k] - meanX);
            squareY += (ys[k] - meanY) * (ys[k] - meanY);
        }
        double spread = SquareRoot(squareX * squareY);
        return spread > 0.0 ? cross / spread : 0.0;
    }

    /// <summary>The `count` features most correlated with the target over these rows (by size; the first on a
    /// tie). Each feature's correlation is written into the table and the chosen ones are marked.</summary>
    public static List<int> Strongest(double[][] columns, double[] ys, List<int> members, int count, TracedGrid table,
        int column)
    {
        var scores = new double[columns.Length];
        for (int j = 0; j < columns.Length; j++)
        {
            double r = Correlation(columns[j], ys, members);
            table.SetReal(j, column, r);
            scores[j] = r * r;
        }
        var chosen = new List<int>();
        for (int n = 0; n < count; n++)
        {
            int best = -1;
            for (int j = 0; j < columns.Length; j++)
            {
                if (!chosen.Contains(j) && (best < 0 || scores[j] > scores[best]))
                {
                    best = j;
                }
            }
            chosen.Add(best);
            table.Mark(best, column, "target");
        }
        chosen.Sort();
        return chosen;
    }

    /// <summary>Fit y = w0 + Σ w_j·feature_j on fitRows by least squares; the mean squared error on
    /// testRows.</summary>
    public static double RegressionError(double[][] columns, double[] ys, List<int> chosen, List<int> fitRows,
        List<int> testRows)
    {
        List<double[]> rows = fitRows.Select(k => new[] { 1.0 }.Concat(chosen.Select(j => columns[j][k])).ToArray()).ToList();
        double[] weights = LeastSquares(rows, fitRows.Select(k => ys[k]).ToList());
        double total = 0.0;
        foreach (int k in testRows)
        {
            double guess = weights[0];
            for (int c = 0; c < chosen.Count; c++)
            {
                guess += weights[c + 1] * columns[chosen[c]][k];
            }
            total += (guess - ys[k]) * (guess - ys[k]);
        }
        return total / testRows.Count;
    }

    /// <summary>Pure noise: no feature has anything to do with the target. Any skill an estimate reports is
    /// imagined.</summary>
    public static void Leak(JsonElement input, Tracer t)
    {
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        int count = input.GetProperty("points").GetInt32();
        int total = count + input.GetProperty("test").GetInt32();
        int width = input.GetProperty("features").GetInt32();
        var columns = new double[width][];
        for (int j = 0; j < width; j++)
        {
            columns[j] = new double[total];
            for (int k = 0; k < total; k++)
            {
                columns[j][k] = prng.NextGaussian();
            }
        }
        var ys = new double[total];
        for (int k = 0; k < total; k++)
        {
            ys[k] = prng.NextGaussian();
        }
        var training = Enumerable.Range(0, count).ToList();
        var test = Enumerable.Range(count, total - count).ToList();
        int folds = input.GetProperty("folds").GetInt32();
        int select = input.GetProperty("select").GetInt32();
        int[] fold = Deal(prng, count, folds);
        t.Legend("target", "Selected feature");
        t.Legend("rejected", "Optimistic estimate");

        TracedGrid table = t.Table("correlation with y", Enumerable.Range(0, width).Select(j => $"x{j + 1}").ToList(),
            ["all points", .. Enumerable.Range(0, folds).Select(f => $"without fold {f + 1}")]);
        TracedGrid estimates = t.Table("estimates", ["leaky CV", "honest CV", "new points", "guess the mean"], ["mean squared error"]);
        TracedPlot chart = t.Plot("error per fold", ["leaky", "honest"], "fold", "mean squared error");
        t.Note($"{width} features of pure noise and a target of pure noise: no model can beat guessing the mean on new points");

        // Leaky: choose the features with every point, then cross-validate only the fitting.
        List<int> leaked = Strongest(columns, ys, training, select, table, 0);
        t.Note($"Choose the {select} features most correlated with y over all {count} points, before any split");
        double leakyTotal = 0.0;
        double honestTotal = 0.0;
        for (int f = 0; f < folds; f++)
        {
            List<int> held = Members(training, fold, f, true);
            List<int> kept = Members(training, fold, f, false);
            double leaky = RegressionError(columns, ys, leaked, kept, held);
            chart.Add("leaky", f + 1, leaky);
            leakyTotal += leaky;
            // Honest: the choice of features is part of the model, so it is made again without the held-out fold.
            List<int> own = Strongest(columns, ys, kept, select, table, f + 1);
            double honest = RegressionError(columns, ys, own, kept, held);
            chart.Add("honest", f + 1, honest);
            honestTotal += honest;
        }
        estimates.SetReal(0, 0, leakyTotal / folds);
        estimates.SetReal(1, 0, honestTotal / folds);
        estimates.SetReal(2, 0, RegressionError(columns, ys, leaked, training, test));
        double mean = 0.0;
        foreach (int k in training)
        {
            mean += ys[k];
        }
        mean /= count;
        double guess = 0.0;
        foreach (int k in test)
        {
            guess += (ys[k] - mean) * (ys[k] - mean);
        }
        estimates.SetReal(3, 0, guess / test.Count);
        if (leakyTotal < honestTotal)
        {
            estimates.Mark(0, 0, "rejected");
            t.Note("The leaky estimate is lower than the honest one: the held-out folds helped choose the features, so they were never really held out");
        }
        else
        {
            t.Note("Here the leaky estimate happens not to be lower: the leak is a bias on average, not a guarantee in every draw");
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        if (input.GetProperty("mode").GetString() == "selection")
        {
            Leak(input, t);
        }
        else
        {
            ChooseDegree(input, t);
        }
    }
}

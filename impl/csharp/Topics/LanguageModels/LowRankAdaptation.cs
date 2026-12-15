// Low-rank adaptation (LoRA): leave a trained weight matrix W frozen and learn a small correction B·A beside it.
//
// The adapted layer computes (W + B·A)·x. Only the thin matrices B (outputs x rank) and A (rank x inputs)
// are trained, by gradient descent on a small regression task whose targets come from W plus a wanted
// change; W itself is never written.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class LowRankAdaptation
{
    /// <summary>The matrix applied to a vector.</summary>
    public static double[] Times(double[][] matrix, double[] x)
    {
        double[] result = new double[matrix.Length];
        for (int i = 0; i < matrix.Length; i++)
        {
            double total = 0.0;
            for (int j = 0; j < x.Length; j++)
            {
                total += matrix[i][j] * x[j];
            }
            result[i] = total;
        }
        return result;
    }

    /// <summary>The update B·A as a full matrix: every row of B against every column of A.</summary>
    public static double[][] Product(double[][] b, double[][] a)
    {
        double[][] result = new double[b.Length][];
        for (int i = 0; i < b.Length; i++)
        {
            result[i] = new double[a[0].Length];
            for (int j = 0; j < a[0].Length; j++)
            {
                double total = 0.0;
                for (int k = 0; k < a.Length; k++)
                {
                    total += b[i][k] * a[k][j];
                }
                result[i][j] = total;
            }
        }
        return result;
    }

    /// <summary>The frozen matrix W and the trainable pair B, A. B starts at zero, so the update B·A starts at zero too.</summary>
    public sealed class Adapter
    {
        private readonly double[][] _frozen;

        public Adapter(double[][] frozen, int rank, Prng prng)
        {
            _frozen = frozen;
            int outputs = frozen.Length;
            int inputs = frozen[0].Length;
            A = new double[rank][];
            for (int k = 0; k < rank; k++)
            {
                A[k] = new double[inputs];
                for (int j = 0; j < inputs; j++)
                {
                    A[k][j] = (prng.NextDouble() - 0.5) * 0.6;
                }
            }
            B = Enumerable.Range(0, outputs).Select(_ => new double[rank]).ToArray();
        }

        public double[][] A { get; }

        public double[][] B { get; }

        /// <summary>The layer's output W·x + B·(A·x), and A·x, which the slopes need.</summary>
        public (double[] Out, double[] Squeezed) Forward(double[] x)
        {
            double[] squeezed = Times(A, x);
            double[] @base = Times(_frozen, x);
            double[] extra = Times(B, squeezed);
            return (@base.Select((value, i) => value + extra[i]).ToArray(), squeezed);
        }

        /// <summary>Half the squared error, averaged over the examples.</summary>
        public double Loss(List<double[]> xs, List<double[]> ys)
        {
            double total = 0.0;
            for (int n = 0; n < xs.Count; n++)
            {
                var (output, _) = Forward(xs[n]);
                for (int i = 0; i < output.Length; i++)
                {
                    total += (output[i] - ys[n][i]) * (output[i] - ys[n][i]);
                }
            }
            return total / (2 * xs.Count);
        }

        /// <summary>One step of gradient descent on A and B. No slope is computed for W: it is frozen.</summary>
        public void Step(List<double[]> xs, List<double[]> ys, double rate)
        {
            int rank = A.Length;
            double[][] slopeA = Enumerable.Range(0, rank).Select(_ => new double[A[0].Length]).ToArray();
            double[][] slopeB = Enumerable.Range(0, B.Length).Select(_ => new double[rank]).ToArray();
            for (int n = 0; n < xs.Count; n++)
            {
                var (output, squeezed) = Forward(xs[n]);
                double[] error = output.Select((value, i) => value - ys[n][i]).ToArray();
                for (int i = 0; i < error.Length; i++)
                {
                    for (int k = 0; k < rank; k++)
                    {
                        slopeB[i][k] += error[i] * squeezed[k];
                    }
                }
                for (int k = 0; k < rank; k++)
                {
                    double back = 0.0; // the error as seen through column k of B
                    for (int i = 0; i < error.Length; i++)
                    {
                        back += B[i][k] * error[i];
                    }
                    for (int j = 0; j < xs[n].Length; j++)
                    {
                        slopeA[k][j] += back * xs[n][j];
                    }
                }
            }
            for (int k = 0; k < rank; k++)
            {
                for (int j = 0; j < A[k].Length; j++)
                {
                    A[k][j] -= rate * slopeA[k][j] / xs.Count;
                }
            }
            for (int i = 0; i < B.Length; i++)
            {
                for (int k = 0; k < rank; k++)
                {
                    B[i][k] -= rate * slopeB[i][k] / xs.Count;
                }
            }
        }
    }

    /// <summary>The labels 1, 2, ... for the rows or columns of a table.</summary>
    private static List<string> Numbered(int count) => Enumerable.Range(1, count).Select(k => k.ToString()).ToList();

    private static void Show(TracedGrid table, double[][] values)
    {
        for (int r = 0; r < values.Length; r++)
        {
            for (int c = 0; c < values[r].Length; c++)
            {
                table.SetReal(r, c, values[r][c]);
            }
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGrid frozenTable = t.Grid("W (frozen)", input.GetProperty("frozen"));
        TracedGrid wantedTable = t.Grid("wanted change", input.GetProperty("wanted"));
        int outputs = frozenTable.Rows;
        int inputs = frozenTable.Cols;
        double[][] frozen = new double[outputs][];
        double[][] wanted = new double[outputs][];
        double[][] goal = new double[outputs][]; // the matrix the fine-tuning should reach: W + the wanted change
        for (int r = 0; r < outputs; r++)
        {
            frozen[r] = new double[inputs];
            wanted[r] = new double[inputs];
            goal[r] = new double[inputs];
            for (int c = 0; c < inputs; c++)
            {
                frozen[r][c] = frozenTable.RealValue(r, c);
                wanted[r][c] = wantedTable.RealValue(r, c);
                goal[r][c] = frozen[r][c] + wanted[r][c];
            }
        }
        int rank = input.GetProperty("rank").GetInt32();
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        var model = new Adapter(frozen, rank, prng);

        // The task: examples whose targets come from the goal.
        var xs = new List<double[]>();
        var ys = new List<double[]>();
        for (int n = 0; n < input.GetProperty("examples").GetInt32(); n++)
        {
            double[] x = new double[inputs];
            for (int j = 0; j < inputs; j++)
            {
                x[j] = prng.NextDouble() * 2.0 - 1.0;
            }
            xs.Add(x);
            ys.Add(Times(goal, x));
        }

        TracedGrid updateTable = t.Table("B·A", Numbered(outputs), Numbered(inputs));
        TracedGrid bTable = t.Table("B", Numbered(outputs), Numbered(rank));
        TracedGrid aTable = t.Table("A", Numbered(rank), Numbered(inputs));
        TracedPlot chart = t.Plot("loss", ["loss"], "epoch", "half mean squared error");
        t.Set("numbers in W", outputs * inputs);
        t.Set("numbers trained", rank * (outputs + inputs));
        Show(bTable, model.B);
        Show(aTable, model.A);
        Show(updateTable, Product(model.B, model.A));

        int epochs = input.GetProperty("epochs").GetInt32();
        int every = input.GetProperty("every").GetInt32();
        int plotEvery = input.GetProperty("plot_every").GetInt32();
        double rate = input.GetProperty("learning_rate").GetDouble();
        for (int epoch = 1; epoch <= epochs; epoch++)
        {
            if ((epoch - 1) % plotEvery == 0)
            {
                chart.Add("loss", epoch - 1, model.Loss(xs, ys));
            }
            model.Step(xs, ys, rate);
            if (epoch % every == 0 || epoch == epochs)
            {
                t.Set("epoch", epoch);
                Show(bTable, model.B);
                Show(aTable, model.A);
                Show(updateTable, Product(model.B, model.A));
            }
        }
        double final = model.Loss(xs, ys);
        chart.Add("loss", epochs, final);
        t.Set("loss", final);
        double gap = 0.0; // the largest difference between the learned update and the wanted change
        double[][] learned = Product(model.B, model.A);
        for (int r = 0; r < outputs; r++)
        {
            for (int c = 0; c < inputs; c++)
            {
                gap = Math.Max(gap, Math.Abs(learned[r][c] - wanted[r][c]));
            }
        }
        t.Set("largest gap", gap);
        if (gap < 0.05)
        {
            t.Note($"B·A matches the wanted change with {rank * (outputs + inputs)} trained numbers; W's {outputs * inputs} were never written");
        }
        else
        {
            t.Note($"Rank {rank} cannot reach the wanted change: the loss has stopped falling above zero");
        }
    }
}

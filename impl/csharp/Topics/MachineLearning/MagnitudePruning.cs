// Magnitude pruning and the lottery ticket: remove the smallest weights of a trained network, in rounds.
//
// A small network is trained on points of the plane. Each round removes the weights smallest in size until a
// given share of all the weights is gone, measures the network as it is, then retrains what is left. The lottery
// ticket check then takes the surviving connections (the mask) back to the start: once with the values they had
// before any training ("rewound"), once with fresh random values, and trains each from there.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class MagnitudePruning
{
    /// <summary>Weights per hidden neuron: from x, from y, and to the output.</summary>
    public const int Parts = 3;

    /// <summary>The task: which points of the square from -1 to 1 are class 1.</summary>
    public static int Label(string rule, double x, double y) => rule switch
    {
        "band" => -0.4 < x && x < 0.4 ? 1 : 0,
        "circle" => x * x + y * y < 0.45 ? 1 : 0,
        _ => x > -0.2 && y > -0.2 ? 1 : 0, // "corner"
    };

    /// <summary>`count` points drawn evenly over the square, each with its class: [x, y, class].</summary>
    public static List<double[]> MakePoints(Prng prng, int count, string rule)
    {
        var points = new List<double[]>();
        for (int n = 0; n < count; n++)
        {
            double x = prng.NextDouble() * 2.0 - 1.0;
            double y = prng.NextDouble() * 2.0 - 1.0;
            points.Add([x, y, Label(rule, x, y)]);
        }
        return points;
    }

    /// <summary>Two inputs, one hidden layer of tanh neurons, one sigmoid output. Weight k belongs to hidden
    /// neuron k / 3: part 0 comes from x, part 1 from y, part 2 goes to the output. Biases are never
    /// pruned.</summary>
    public sealed class Network(double[][] hiddenWeights, double[] hiddenBiases, double[] outputWeights, double outputBias)
    {
        public double[][] HiddenWeights { get; } = hiddenWeights.Select(w => new[] { w[0], w[1] }).ToArray();
        public double[] HiddenBiases { get; } = (double[])hiddenBiases.Clone();
        public double[] OutputWeights { get; } = (double[])outputWeights.Clone();
        public double OutputBias { get; set; } = outputBias;

        public Network Copy() => new(HiddenWeights, HiddenBiases, OutputWeights, OutputBias);

        public int Size => Parts * HiddenBiases.Length;

        public double Weight(int k)
        {
            int j = k / Parts;
            return k % Parts == 2 ? OutputWeights[j] : HiddenWeights[j][k % Parts];
        }

        public void SetWeight(int k, double value)
        {
            int j = k / Parts;
            if (k % Parts == 2)
            {
                OutputWeights[j] = value;
            }
            else
            {
                HiddenWeights[j][k % Parts] = value;
            }
        }

        public double[] HiddenOutputs(double x, double y)
        {
            var outputs = new double[HiddenBiases.Length];
            for (int j = 0; j < HiddenBiases.Length; j++)
            {
                outputs[j] = Fmath.Tanh(HiddenBiases[j] + HiddenWeights[j][0] * x + HiddenWeights[j][1] * y);
            }
            return outputs;
        }

        /// <summary>The probability the network gives to class 1.</summary>
        public double Predict(double x, double y)
        {
            double[] hidden = HiddenOutputs(x, y);
            double total = OutputBias;
            for (int j = 0; j < hidden.Length; j++)
            {
                total += OutputWeights[j] * hidden[j];
            }
            return Fmath.Sigmoid(total);
        }
    }

    /// <summary>Weights drawn evenly from -1 to 1, biases at zero.</summary>
    public static Network RandomNetwork(int hidden, Prng prng)
    {
        var hiddenWeights = new double[hidden][];
        for (int j = 0; j < hidden; j++)
        {
            double fromX = prng.NextDouble() * 2.0 - 1.0;
            double fromY = prng.NextDouble() * 2.0 - 1.0;
            hiddenWeights[j] = [fromX, fromY];
        }
        var outputWeights = new double[hidden];
        for (int j = 0; j < hidden; j++)
        {
            outputWeights[j] = prng.NextDouble() * 2.0 - 1.0;
        }
        return new Network(hiddenWeights, new double[hidden], outputWeights, 0.0);
    }

    /// <summary>Full-batch gradient descent on the mean cross-entropy. A removed weight stays at zero: it is never
    /// updated.</summary>
    public static void Train(Network network, bool[] alive, List<double[]> points, int epochs, double rate)
    {
        int hidden = network.HiddenBiases.Length;
        for (int epoch = 0; epoch < epochs; epoch++)
        {
            var slopes = new double[network.Size];
            var biasSlopes = new double[hidden];
            double outputBiasSlope = 0.0;
            foreach (double[] point in points)
            {
                double x = point[0];
                double y = point[1];
                double[] values = network.HiddenOutputs(x, y);
                double total = network.OutputBias;
                for (int j = 0; j < hidden; j++)
                {
                    total += network.OutputWeights[j] * values[j];
                }
                double error = Fmath.Sigmoid(total) - point[2];
                outputBiasSlope += error;
                for (int j = 0; j < hidden; j++)
                {
                    slopes[Parts * j + 2] += error * values[j];
                    double back = error * network.OutputWeights[j] * (1.0 - values[j] * values[j]);
                    slopes[Parts * j] += back * x;
                    slopes[Parts * j + 1] += back * y;
                    biasSlopes[j] += back;
                }
            }
            int count = points.Count;
            for (int k = 0; k < network.Size; k++)
            {
                if (alive[k])
                {
                    network.SetWeight(k, network.Weight(k) - rate * slopes[k] / count);
                }
            }
            for (int j = 0; j < hidden; j++)
            {
                network.HiddenBiases[j] -= rate * biasSlopes[j] / count;
            }
            network.OutputBias -= rate * outputBiasSlope / count;
        }
    }

    /// <summary>The percentage of points the network puts in the right class.</summary>
    public static int Accuracy(Network network, List<double[]> points)
    {
        int right = 0;
        foreach (double[] point in points)
        {
            if ((network.Predict(point[0], point[1]) >= 0.5) == (point[2] == 1.0))
            {
                right++;
            }
        }
        return 100 * right / points.Count;
    }

    /// <summary>Remove the smallest surviving weights (by size; the lower number first on a tie) until `keep` are
    /// left.</summary>
    public static int Prune(Network network, bool[] alive, int keep)
    {
        var survivors = Enumerable.Range(0, network.Size).Where(k => alive[k]).ToList();
        survivors.Sort((a, b) =>
        {
            int bySize = Math.Abs(network.Weight(a)).CompareTo(Math.Abs(network.Weight(b)));
            return bySize != 0 ? bySize : a.CompareTo(b);
        });
        int removed = 0;
        for (int n = 0; n < survivors.Count - keep; n++)
        {
            alive[survivors[n]] = false;
            network.SetWeight(survivors[n], 0.0);
            removed++;
        }
        return removed;
    }

    /// <summary>A copy of the network with the removed weights set to zero.</summary>
    public static Network Masked(Network network, bool[] alive)
    {
        Network copy = network.Copy();
        for (int k = 0; k < copy.Size; k++)
        {
            if (!alive[k])
            {
                copy.SetWeight(k, 0.0);
            }
        }
        return copy;
    }

    private static void ShowWeights(Network network, TracedNet view)
    {
        view.SetWeights(1, network.HiddenWeights, network.HiddenBiases);
        view.SetWeights(2, [network.OutputWeights], [network.OutputBias]);
    }

    /// <summary>Draw the weights (a removed one is a faint zero) and the network's output over the plane.</summary>
    public static void Show(Network network, TracedNet view, TracedPlane plane)
    {
        ShowWeights(network, view);
        plane.SetField(21, 21, network.Predict, false, 0.0, 1.0);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        string rule = input.GetProperty("rule").GetString()!;
        List<double[]> training = MakePoints(prng, input.GetProperty("train").GetInt32(), rule);
        List<double[]> test = MakePoints(prng, input.GetProperty("test").GetInt32(), rule);
        int hidden = input.GetProperty("hidden").GetInt32();
        int epochs = input.GetProperty("epochs").GetInt32();
        double rate = input.GetProperty("rate").GetDouble();
        Network network = RandomNetwork(hidden, prng);
        Network start = network.Copy(); // the values every weight had before training, kept for rewinding
        var alive = Enumerable.Repeat(true, network.Size).ToArray();
        int total = network.Size;

        t.Legend("done", "Rewound beats a fresh start");
        t.Legend("rejected", "No better than the commoner class");
        TracedNet view = t.Net("network", [2, hidden, 1], ["x", "y"], ["class 1"]);
        TracedPlane plane = t.Plane("output", input.GetProperty("plane"));
        foreach (double[] point in training)
        {
            int dot = plane.Add(point[0], point[1]);
            plane.Group(dot, (int)point[2]);
        }
        List<int> rounds = input.GetProperty("rounds").EnumerateArray().Select(v => v.GetInt32()).ToList();
        List<string> rows = ["dense", .. rounds.Select(share => $"{share}% removed")];
        TracedGrid table = t.Table("rounds", rows, ["weights", "pruned", "retrained", "rewound", "fresh start"]);
        TracedPlot chart = t.Plot("test accuracy", ["pruned", "retrained", "rewound", "fresh start"],
            "% of weights removed", "test accuracy %", yMin: 0, yMax: 100);
        int ones = 0;
        foreach (double[] point in test)
        {
            if (point[2] == 1.0)
            {
                ones++;
            }
        }
        int majority = 100 * Math.Max(ones, test.Count - ones) / test.Count;
        chart.Reference("always the commoner class", majority);

        Train(network, alive, training, epochs, rate);
        int dense = Accuracy(network, test);
        Show(network, view, plane);
        table.Set(0, 0, total);
        table.Set(0, 1, dense);
        chart.Reference("dense", dense);
        t.Note($"The dense network after {epochs} epochs: {total} weights, {dense}% right on {test.Count} test points");

        int bestGap = 0;
        int bestRound = 0;
        int keep = total;
        for (int r = 0; r < rounds.Count; r++)
        {
            int row = r + 1;
            int share = rounds[r];
            keep = total - (total * share + 50) / 100;
            int removed = Prune(network, alive, keep);
            t.Set("weights left", keep);
            Show(network, view, plane);
            int pruned = Accuracy(network, test);
            table.Set(row, 0, keep);
            table.Set(row, 1, pruned);
            chart.Add("pruned", share, pruned);
            t.Note($"Remove the {removed} smallest weights: {keep} of {total} are left, and without retraining {pruned}% are right");

            Train(network, alive, training, input.GetProperty("retrain").GetInt32(), rate);
            Show(network, view, plane);
            int retrained = Accuracy(network, test);
            table.Set(row, 2, retrained);
            chart.Add("retrained", share, retrained);

            // The lottery ticket check: the same mask, trained from the start.
            Network ticket = Masked(start, alive);
            ShowWeights(ticket, view);
            Train(ticket, alive, training, epochs, rate);
            Show(ticket, view, plane);
            int rewound = Accuracy(ticket, test);
            table.Set(row, 3, rewound);
            chart.Add("rewound", share, rewound);

            Network fresh = Masked(RandomNetwork(hidden, prng), alive);
            ShowWeights(fresh, view);
            Train(fresh, alive, training, epochs, rate);
            Show(fresh, view, plane);
            int restarted = Accuracy(fresh, test);
            table.Set(row, 4, restarted);
            chart.Add("fresh start", share, restarted);
            if (rewound - restarted > bestGap)
            {
                bestGap = rewound - restarted;
                bestRound = row;
            }
            t.Note($"Retrained, the pruned network gets {retrained}%. The same {keep} connections trained from the start: {rewound}% with their original starting values, {restarted}% with fresh ones");
            Show(network, view, plane);
        }

        if (bestGap >= 5)
        {
            table.Mark(bestRound, 3, "done");
            t.Note($"At {rows[bestRound]} the rewound ticket beats a fresh start by {bestGap} points: here the starting values matter, not only which connections survive");
        }
        else
        {
            t.Note("Fresh starting values do as well as the rewound ones here: on this task the mask alone carries what was learnt");
        }
        int last = rounds.Count;
        if (table.Value(last, 2) <= majority + 2)
        {
            table.Mark(last, 2, "rejected");
            t.Note($"With {keep} weights left even retraining does no better than always answering the commoner class ({majority}%): too much was removed");
        }
    }
}

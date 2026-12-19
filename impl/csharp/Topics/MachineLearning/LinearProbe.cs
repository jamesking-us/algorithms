// Linear probe: train a logistic regression on a layer's activations to see what can be read from them with a straight cut.
//
// The network is small and fixed: its weights are the input. Random points are run through it, the activations
// of each hidden layer are kept, and a probe (one weight per unit and a bias) is trained at each layer to
// predict a property of the point. Accuracy is measured on points the probe never saw. The same probe is then
// trained on shuffled labels: whatever it scores there, it scores by memorising.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class LinearProbe
{
    /// <summary>Held-out accuracy, in percent, from which a property counts as read by the probe.</summary>
    public const int Readable = 90;

    /// <summary>Fully connected layers: each hidden layer is a ReLU of weights · (the layer before) + biases,
    /// and the output layer is the same sum without the ReLU.</summary>
    public sealed class Network(JsonElement layers)
    {
        public double[][][] Weights { get; } = layers.EnumerateArray()
            .Select(layer => layer.GetProperty("weights").EnumerateArray()
                .Select(row => row.EnumerateArray().Select(v => v.GetDouble()).ToArray())
                .ToArray())
            .ToArray();

        public double[][] Biases { get; } = layers.EnumerateArray()
            .Select(layer => layer.GetProperty("biases").EnumerateArray().Select(v => v.GetDouble()).ToArray())
            .ToArray();

        /// <summary>The values of every layer for one input point: the hidden layers in order, then the
        /// output.</summary>
        public double[][] Activations(double[] point)
        {
            double[][] result = new double[Weights.Length][];
            double[] values = point;
            int last = Weights.Length - 1;
            for (int k = 0; k < Weights.Length; k++)
            {
                double[] layer = new double[Weights[k].Length];
                for (int j = 0; j < layer.Length; j++)
                {
                    double total = Biases[k][j];
                    for (int i = 0; i < values.Length; i++)
                    {
                        total += Weights[k][j][i] * values[i];
                    }
                    layer[j] = k == last || total > 0.0 ? total : 0.0;
                }
                result[k] = layer;
                values = layer;
            }
            return result;
        }
    }

    /// <summary>The property the probe is asked to predict. Each is a fact about the input point alone.</summary>
    public static bool HasProperty(string kind, double[] point)
    {
        double x = point[0];
        double y = point[1];
        switch (kind)
        {
            case "same sign":
                return x * y > 0.0;
            case "right half":
                return x > 0.0;
            case "checkerboard":
                // Squares half a unit wide, alternately in and out.
                int column = (int)((x + 1.0) * 2.0);
                int row = (int)((y + 1.0) * 2.0);
                return (column + row) % 2 == 0;
            default:
                return x + y > 0.0; // "upper right"
        }
    }

    /// <summary>log(sigmoid(x)), arranged so that neither tail overflows.</summary>
    public static double LogSigmoid(double x) =>
        x >= 0.0 ? -Fmath.Log(1.0 + Fmath.Exp(-x)) : x - Fmath.Log(1.0 + Fmath.Exp(x));

    /// <summary>Logistic regression: a weight for each unit of the layer, and a bias.</summary>
    public sealed class Probe(int width)
    {
        public double[] Weights { get; } = new double[width];
        public double Bias { get; private set; }

        public double Score(double[] activation)
        {
            double total = Bias;
            for (int i = 0; i < Weights.Length; i++)
            {
                total += Weights[i] * activation[i];
            }
            return total;
        }

        public bool Predicts(double[] activation) => Score(activation) > 0.0;

        /// <summary>The mean of -log(probability given to the true label).</summary>
        public double Loss(double[][] activations, IReadOnlyList<bool> labels)
        {
            double total = 0.0;
            for (int k = 0; k < labels.Count; k++)
            {
                double score = Score(activations[k]);
                total -= labels[k] ? LogSigmoid(score) : LogSigmoid(-score);
            }
            return total / labels.Count;
        }

        /// <summary>One step of gradient descent on the loss over all the training points.</summary>
        public void Step(double[][] activations, IReadOnlyList<bool> labels, double rate)
        {
            double[] slope = new double[Weights.Length];
            double biasSlope = 0.0;
            for (int k = 0; k < labels.Count; k++)
            {
                double error = Fmath.Sigmoid(Score(activations[k])) - (labels[k] ? 1.0 : 0.0);
                for (int i = 0; i < slope.Length; i++)
                {
                    slope[i] += error * activations[k][i];
                }
                biasSlope += error;
            }
            int count = labels.Count;
            for (int i = 0; i < slope.Length; i++)
            {
                Weights[i] -= rate * slope[i] / count;
            }
            Bias -= rate * biasSlope / count;
        }

        public double Accuracy(double[][] activations, IReadOnlyList<bool> labels)
        {
            int right = 0;
            for (int k = 0; k < labels.Count; k++)
            {
                if (Predicts(activations[k]) == labels[k])
                {
                    right++;
                }
            }
            return (double)right / labels.Count;
        }
    }

    /// <summary>Fit the probe, adding its loss to the chart every `every` epochs.</summary>
    private static void Train(Probe probe, double[][] activations, IReadOnlyList<bool> labels, double rate, int epochs,
        int every, TracedPlot chart, string name)
    {
        chart.Add(name, 0, probe.Loss(activations, labels));
        for (int epoch = 1; epoch <= epochs; epoch++)
        {
            probe.Step(activations, labels, rate);
            if (epoch % every == 0 || epoch == epochs)
            {
                chart.Add(name, epoch, probe.Loss(activations, labels));
            }
        }
    }

    /// <summary>A share as a whole percentage, rounded half away from zero.</summary>
    public static int Percent(double share)
    {
        double scaled = share * 100.0;
        return scaled >= 0.0 ? (int)(scaled + 0.5) : -(int)(-scaled + 0.5);
    }

    /// <summary>Newton's method for the square root: the same steps in every language.</summary>
    public static double SquareRoot(double x)
    {
        if (x <= 0.0)
        {
            return 0.0;
        }
        double guess = x > 1.0 ? x : 1.0;
        for (int k = 0; k < 80; k++)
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

    /// <summary>The cosine of the angle between two directions; 0 if either has no length.</summary>
    public static double Cosine(double[] a, double[] b)
    {
        double dot = 0.0;
        double aSquare = 0.0;
        double bSquare = 0.0;
        for (int i = 0; i < a.Length; i++)
        {
            dot += a[i] * b[i];
            aSquare += a[i] * a[i];
            bSquare += b[i] * b[i];
        }
        double length = SquareRoot(aSquare) * SquareRoot(bSquare);
        return length > 0.0 ? dot / length : 0.0;
    }

    /// <summary>Points spread evenly over the square from -1 to 1.</summary>
    public static double[][] MakePoints(Prng prng, int count)
    {
        double[][] points = new double[count][];
        for (int n = 0; n < count; n++)
        {
            double x = 2.0 * prng.NextDouble() - 1.0;
            double y = 2.0 * prng.NextDouble() - 1.0;
            points[n] = [x, y];
        }
        return points;
    }

    /// <summary>The same labels dealt out to the points at random: the control task.</summary>
    private static List<bool> Shuffled(List<bool> labels, Prng prng)
    {
        var copy = new List<bool>(labels);
        prng.Shuffle(copy);
        return copy;
    }

    /// <summary>Mark the held-out points this probe gets wrong, and clear the marks of the probe
    /// before.</summary>
    private static void ShowMistakes(Probe probe, double[][] activations, List<bool> labels, TracedPlane plane,
        List<int> dots)
    {
        var wrong = new List<int>();
        for (int k = 0; k < dots.Count; k++)
        {
            if (probe.Predicts(activations[k]) != labels[k])
            {
                wrong.Add(dots[k]);
            }
        }
        plane.MarkAll(dots, "idle");
        if (wrong.Count > 0)
        {
            plane.MarkAll(wrong, "target");
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var network = new Network(input.GetProperty("layers"));
        string kind = input.GetProperty("property").GetString()!;
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        double[][] trainPoints = MakePoints(prng, input.GetProperty("train").GetInt32());
        double[][] testPoints = MakePoints(prng, input.GetProperty("held_out").GetInt32());
        List<bool> trainLabels = trainPoints.Select(p => HasProperty(kind, p)).ToList();
        List<bool> testLabels = testPoints.Select(p => HasProperty(kind, p)).ToList();
        List<bool> controlTrain = Shuffled(trainLabels, prng);
        List<bool> controlTest = Shuffled(testLabels, prng);
        double[][][] trainActivations = trainPoints.Select(network.Activations).ToArray();
        double[][][] testActivations = testPoints.Select(network.Activations).ToArray();
        t.Legend("target", "Probe wrong");
        t.Legend("done", "Read by the probe");

        int depth = network.Weights.Length;
        int[] sizes = [2, .. network.Biases.Select(biases => biases.Length)];
        TracedNet net = t.Net("network", sizes, ["x", "y"],
            input.GetProperty("outputs").EnumerateArray().Select(name => name.GetString()!));
        for (int k = 0; k < depth; k++)
        {
            net.SetWeights(k + 1, network.Weights[k], network.Biases[k]);
        }
        net.Activate(0, testPoints[0]);
        for (int k = 0; k < depth; k++)
        {
            net.Activate(k + 1, testActivations[0][k]);
        }
        TracedPlane plane = t.Plane("held-out points", input.GetProperty("plane"));
        var dots = new List<int>();
        for (int k = 0; k < testPoints.Length; k++)
        {
            dots.Add(plane.Add(testPoints[k][0], testPoints[k][1], null, testLabels[k] ? "diamond" : "dot"));
        }
        t.Set("property", kind);
        t.Note($"Diamonds have the property '{kind}', dots do not; the probes never train on these points");

        int[] probed = input.GetProperty("probed").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        List<string> names = probed.Select(layer => $"layer {layer}").ToList();
        TracedPlot chart = t.Plot("probe loss", [.. names, .. names.Select(name => name + " shuffled")], "epoch",
            "loss on the training points");
        TracedGrid table = t.Table("accuracy", names, ["train %", "held-out %", "shuffled train %", "shuffled held-out %"]);
        double rate = input.GetProperty("rate").GetDouble();
        int epochs = input.GetProperty("epochs").GetInt32();
        int every = input.GetProperty("every").GetInt32();
        var heldOut = new List<int>();
        var memorised = new List<int>();
        int overlap = 0;
        bool compared = false; // whether the last probe could be compared with the output weights
        for (int row = 0; row < probed.Length; row++)
        {
            int layer = probed[row] - 1;
            double[][] inputs = trainActivations.Select(a => a[layer]).ToArray();
            double[][] tests = testActivations.Select(a => a[layer]).ToArray();

            var probe = new Probe(inputs[0].Length);
            Train(probe, inputs, trainLabels, rate, epochs, every, chart, names[row]);
            table.Set(row, 0, Percent(probe.Accuracy(inputs, trainLabels)));
            int accuracy = Percent(probe.Accuracy(tests, testLabels));
            table.Set(row, 1, accuracy);
            ShowMistakes(probe, tests, testLabels, plane, dots);
            heldOut.Add(accuracy);
            if (accuracy >= Readable)
            {
                table.Mark(row, 1, "done");
            }

            // The control: the same activations, the same number of each label, but no rule joining them.
            var control = new Probe(inputs[0].Length);
            Train(control, inputs, controlTrain, rate, epochs, every, chart, names[row] + " shuffled");
            int fitted = Percent(control.Accuracy(inputs, controlTrain));
            table.Set(row, 2, fitted);
            table.Set(row, 3, Percent(control.Accuracy(tests, controlTest)));
            memorised.Add(fitted);

            if (probed[row] == depth - 1 && network.Weights[depth - 1].Length == 1 && accuracy >= Readable)
            {
                // The output is a weighted sum of this layer: does it read along the direction the probe found?
                overlap = Percent(Cosine(probe.Weights, network.Weights[depth - 1][0]));
                compared = true;
            }
        }

        int best = 0;
        int worst = heldOut[0];
        for (int row = 0; row < probed.Length; row++)
        {
            if (heldOut[row] > heldOut[best])
            {
                best = row;
            }
            if (heldOut[row] < worst)
            {
                worst = heldOut[row];
            }
        }
        if (memorised[best] >= Readable)
        {
            t.Note($"The same probe fits {memorised[best]}% of shuffled labels on its training points: a high training accuracy proves nothing here");
        }
        else if (heldOut[best] < Readable)
        {
            t.Note($"No probe here reads '{kind}' ({heldOut[best]}% held out at best): a probe finds only what is laid out along a line");
        }
        else if (worst >= Readable)
        {
            t.Note($"'{kind}' can be read with a straight cut at every layer probed");
        }
        else
        {
            t.Note($"'{kind}' can be read with a straight cut at {names[best]} ({heldOut[best]}%); the other probes fall short");
        }
        if (compared)
        {
            t.Set("probe along output weights %", overlap);
            if (-50 < overlap && overlap < 50)
            {
                t.Note($"The output's weights are almost at right angles to the probe's ({overlap}%): readable here, but the output does not read along this direction");
            }
            else
            {
                t.Note($"The output's weights run along the probe's direction ({overlap}%): the network computes its answer along it");
            }
        }
    }
}

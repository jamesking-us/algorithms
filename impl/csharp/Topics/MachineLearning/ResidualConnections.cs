// Residual connections and normalisation: what lets a deep, narrow network train at all.
//
// One network, three wirings, the same starting weights. Plain: each layer replaces the signal,
// h = ReLU(W·h + b). Residual: each layer adds to it, h = h + ReLU(W·h + b). Residual with normalisation:
// the layer reads the signal rescaled to size 1, h = h + ReLU(W·(h / rms(h)) + b). Gradient descent with
// momentum fits a curve; the bars show how much of the error signal reaches each layer on the way back.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class ResidualConnections
{
    /// <summary>A loss above this (or not a number) means training has blown up.</summary>
    public const double Limit = 10000.0;

    /// <summary>A loss below this counts as having fitted the curve.</summary>
    public const double Fitted = 0.02;

    /// <summary>A first layer whose bar is this low (percent of the largest) gets next to no error
    /// signal.</summary>
    public const int Starved = 5;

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

    private static double[][] Zeros(int rows, int cols)
    {
        double[][] matrix = new double[rows][];
        for (int r = 0; r < rows; r++)
        {
            matrix[r] = new double[cols];
        }
        return matrix;
    }

    private static double[][][] Zeros(int layers, int rows, int cols)
    {
        double[][][] block = new double[layers][][];
        for (int k = 0; k < layers; k++)
        {
            block[k] = Zeros(rows, cols);
        }
        return block;
    }

    /// <summary>What one forward pass leaves behind: the signal after each layer, and each layer's input and
    /// output.</summary>
    public sealed class Pass
    {
        /// <summary>Streams[k] is the signal entering layer k; the last one feeds the output.</summary>
        public List<double[]> Streams { get; } = [];

        /// <summary>The size each layer divided its input by (1 unless normalising).</summary>
        public List<double> Sizes { get; } = [];

        /// <summary>What each layer read.</summary>
        public List<double[]> Reads { get; } = [];

        /// <summary>What each layer computed.</summary>
        public List<double[]> Branches { get; } = [];

        public double Output { get; set; }
    }

    /// <summary>One number in, `depth` layers of `width` units, one number out.</summary>
    public sealed class DeepNetwork
    {
        public int Depth { get; }
        public int Width { get; }
        public string Wiring { get; }
        public double[] WIn { get; }
        public double[] BIn { get; }
        public double[][][] Weights { get; }
        public double[][] Biases { get; }
        public double[] WOut { get; }
        public double BOut { get; set; }

        // One velocity per parameter, for momentum.
        public double[] VWIn { get; }
        public double[] VBIn { get; }
        public double[][][] VWeights { get; }
        public double[][] VBiases { get; }
        public double[] VWOut { get; }
        public double VBOut { get; set; }

        public DeepNetwork(int depth, int width, string wiring, Prng prng, double scale)
        {
            Depth = depth;
            Width = width;
            Wiring = wiring;
            WIn = new double[width];
            for (int i = 0; i < width; i++)
            {
                WIn[i] = prng.NextGaussian();
            }
            BIn = new double[width];
            Weights = Zeros(depth, width, width);
            for (int layer = 0; layer < depth; layer++)
            {
                for (int j = 0; j < width; j++)
                {
                    for (int i = 0; i < width; i++)
                    {
                        Weights[layer][j][i] = prng.NextGaussian() * scale;
                    }
                }
            }
            Biases = Zeros(depth, width);
            WOut = new double[width];
            for (int i = 0; i < width; i++)
            {
                WOut[i] = prng.NextGaussian() * 0.5;
            }
            VWIn = new double[width];
            VBIn = new double[width];
            VWeights = Zeros(depth, width, width);
            VBiases = Zeros(depth, width);
            VWOut = new double[width];
        }

        /// <summary>Run one input through the network, keeping what the backward pass will need.</summary>
        public Pass Forward(double x)
        {
            var run = new Pass();
            double[] h = new double[Width];
            for (int i = 0; i < Width; i++)
            {
                h[i] = WIn[i] * x + BIn[i];
            }
            run.Streams.Add(h);
            for (int layer = 0; layer < Depth; layer++)
            {
                double size = 1.0;
                double[] read = h;
                if (Wiring == "residual+norm")
                {
                    double sum = 0.0;
                    for (int i = 0; i < Width; i++)
                    {
                        sum += h[i] * h[i];
                    }
                    size = SquareRoot(sum / Width + 1e-6);
                    read = new double[Width];
                    for (int i = 0; i < Width; i++)
                    {
                        read[i] = h[i] / size;
                    }
                }
                double[] branch = new double[Width];
                for (int j = 0; j < Width; j++)
                {
                    double sum = Biases[layer][j];
                    for (int i = 0; i < Width; i++)
                    {
                        sum += Weights[layer][j][i] * read[i];
                    }
                    branch[j] = sum > 0.0 ? sum : 0.0;
                }
                run.Sizes.Add(size);
                run.Reads.Add(read);
                run.Branches.Add(branch);
                if (Wiring == "plain")
                {
                    h = branch;
                }
                else
                {
                    double[] next = new double[Width];
                    for (int i = 0; i < Width; i++)
                    {
                        next[i] = h[i] + branch[i];
                    }
                    h = next;
                }
                run.Streams.Add(h);
            }
            double total = BOut;
            for (int i = 0; i < Width; i++)
            {
                total += WOut[i] * h[i];
            }
            run.Output = total;
            return run;
        }

        public double Predict(double x) => Forward(x).Output;
    }

    /// <summary>The slope of the loss for every parameter, summed over the examples, and the error signal per
    /// layer.</summary>
    public sealed class Slopes(int depth, int width)
    {
        public double[] WIn { get; } = new double[width];
        public double[] BIn { get; } = new double[width];
        public double[][][] Weights { get; } = Zeros(depth, width, width);
        public double[][] Biases { get; } = Zeros(depth, width);
        public double[] WOut { get; } = new double[width];
        public double BOut { get; set; }

        /// <summary>The mean size of the error arriving at each layer's units.</summary>
        public double[] Signal { get; } = new double[depth];

        public double Loss { get; set; }
    }

    /// <summary>Backpropagation over all the examples: the mean squared error and its slope for every
    /// parameter.</summary>
    public static Slopes Backward(DeepNetwork net, double[] xs, double[] ys)
    {
        var slopes = new Slopes(net.Depth, net.Width);
        int count = xs.Length;
        int width = net.Width;
        for (int k = 0; k < count; k++)
        {
            Pass run = net.Forward(xs[k]);
            double error = run.Output - ys[k];
            slopes.Loss += error * error / count;
            double dOut = 2.0 * error / count;
            slopes.BOut += dOut;
            double[] last = run.Streams[net.Depth];
            double[] dStream = new double[width]; // the slope of the loss for the signal leaving the current layer
            for (int i = 0; i < width; i++)
            {
                slopes.WOut[i] += dOut * last[i];
                dStream[i] = dOut * net.WOut[i];
            }
            for (int layer = net.Depth - 1; layer >= 0; layer--)
            {
                // Through the ReLU: a unit that is switched off passes nothing back.
                double[] dBranch = new double[width];
                for (int j = 0; j < width; j++)
                {
                    dBranch[j] = run.Branches[layer][j] > 0.0 ? dStream[j] : 0.0;
                }
                double[] dRead = new double[width];
                for (int j = 0; j < width; j++)
                {
                    slopes.Signal[layer] += Math.Abs(dBranch[j]) / width;
                    slopes.Biases[layer][j] += dBranch[j];
                    for (int i = 0; i < width; i++)
                    {
                        slopes.Weights[layer][j][i] += dBranch[j] * run.Reads[layer][i];
                        dRead[i] += dBranch[j] * net.Weights[layer][j][i];
                    }
                }
                if (net.Wiring == "residual+norm")
                {
                    // Through h / rms(h): the part of the slope along h itself is removed.
                    double[] h = run.Streams[layer];
                    double size = run.Sizes[layer];
                    double along = 0.0;
                    for (int i = 0; i < width; i++)
                    {
                        along += dRead[i] * h[i];
                    }
                    for (int i = 0; i < width; i++)
                    {
                        dRead[i] = dRead[i] / size - h[i] * along / (width * size * size * size);
                    }
                }
                if (net.Wiring == "plain")
                {
                    dStream = dRead;
                }
                else
                {
                    // The skip connection: the slope passes straight through, and the layer's own share is added.
                    for (int i = 0; i < width; i++)
                    {
                        dStream[i] = dStream[i] + dRead[i];
                    }
                }
            }
            for (int i = 0; i < width; i++)
            {
                slopes.WIn[i] += dStream[i] * xs[k];
                slopes.BIn[i] += dStream[i];
            }
        }
        return slopes;
    }

    /// <summary>One step of gradient descent with momentum on every parameter.</summary>
    public static void Update(DeepNetwork net, Slopes slopes, double rate, double momentum)
    {
        int width = net.Width;
        for (int i = 0; i < width; i++)
        {
            net.VWIn[i] = momentum * net.VWIn[i] - rate * slopes.WIn[i];
            net.WIn[i] += net.VWIn[i];
            net.VBIn[i] = momentum * net.VBIn[i] - rate * slopes.BIn[i];
            net.BIn[i] += net.VBIn[i];
            net.VWOut[i] = momentum * net.VWOut[i] - rate * slopes.WOut[i];
            net.WOut[i] += net.VWOut[i];
        }
        net.VBOut = momentum * net.VBOut - rate * slopes.BOut;
        net.BOut += net.VBOut;
        for (int layer = 0; layer < net.Depth; layer++)
        {
            for (int j = 0; j < width; j++)
            {
                net.VBiases[layer][j] = momentum * net.VBiases[layer][j] - rate * slopes.Biases[layer][j];
                net.Biases[layer][j] += net.VBiases[layer][j];
                for (int i = 0; i < width; i++)
                {
                    net.VWeights[layer][j][i] = momentum * net.VWeights[layer][j][i] - rate * slopes.Weights[layer][j][i];
                    net.Weights[layer][j][i] += net.VWeights[layer][j][i];
                }
            }
        }
    }

    /// <summary>The mean size of the signal leaving the last layer, as a percentage of its size entering the
    /// first.</summary>
    public static int ForwardGrowth(DeepNetwork net, double[] xs)
    {
        double first = 0.0;
        double last = 0.0;
        foreach (double x in xs)
        {
            Pass run = net.Forward(x);
            for (int i = 0; i < net.Width; i++)
            {
                first += Math.Abs(run.Streams[0][i]);
                last += Math.Abs(run.Streams[net.Depth][i]);
            }
        }
        if (first == 0.0)
        {
            return 0;
        }
        return (int)(last / first * 100.0 + 0.5);
    }

    /// <summary>Each layer's error signal as a percentage of the largest; only the bars that change are
    /// rewritten.</summary>
    private static void ShowSignal(double[] signal, TracedArray bars)
    {
        double largest = 0.0;
        foreach (double value in signal)
        {
            if (value > largest)
            {
                largest = value;
            }
        }
        for (int layer = 0; layer < signal.Length; layer++)
        {
            int share = largest > 0.0 ? (int)(signal[layer] / largest * 100.0 + 0.5) : 0;
            if (bars.Peek(layer) != share)
            {
                bars.Set(layer, share);
            }
        }
    }

    private static double Clamp(double value, double low, double high) =>
        value < low ? low : value > high ? high : value;

    public static void Run(JsonElement input, Tracer t)
    {
        int depth = input.GetProperty("depth").GetInt32();
        string wiring = input.GetProperty("wiring").GetString()!;
        int count = input.GetProperty("points").GetInt32();
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        var net = new DeepNetwork(depth, input.GetProperty("width").GetInt32(), wiring, prng,
            input.GetProperty("start").GetDouble());
        double[] xs = new double[count];
        double[] ys = new double[count];
        for (int k = 0; k < count; k++)
        {
            xs[k] = -1.0 + 2.0 * k / (count - 1);
            ys[k] = Fmath.Sin(Fmath.Pi * xs[k]);
        }

        t.Legend("target", "The network's curve");
        TracedPlane plane = t.Plane("fit", input.GetProperty("plane"));
        double low = plane.YMin;
        double high = plane.YMax;
        for (int k = 0; k < count; k++)
        {
            plane.Add(xs[k], ys[k]);
        }
        TracedArray bars = t.Array("error signal per layer", new int[depth]);
        bars.Pointer("nearest the input", 0);
        bars.Pointer("nearest the output", depth - 1);
        int epochs = input.GetProperty("epochs").GetInt32();
        TracedPlot chart = t.Plot("loss", ["loss", "fitted below this"], "epoch", "mean squared error");
        chart.Add("fitted below this", 0, Fitted);
        chart.Add("fitted below this", epochs, Fitted);
        double rate = input.GetProperty("rate").GetDouble();
        double momentum = input.GetProperty("momentum").GetDouble();
        t.Set("wiring", wiring);
        t.Set("rate", rate);
        int growth = ForwardGrowth(net, xs);
        t.Set("signal after the last layer, % of the first", growth);
        if (growth <= 2 && wiring == "plain")
        {
            t.Note("The signal has all but faded out by the last layer; the error signal fades the same way on its way back");
        }
        else if (growth >= 300 && wiring == "residual")
        {
            t.Note("Every layer adds to the signal it reads, so the signal grows from layer to layer, and so does the error coming back");
        }
        else if (wiring == "residual+norm")
        {
            t.Note("Every layer reads the signal rescaled to size 1, so what it adds does not grow with the signal");
        }

        int every = input.GetProperty("every").GetInt32();
        double firstLoss = 0.0;
        double lastLoss = 0.0;
        int silent = 0; // layers that no error signal entered at all in the last pass
        for (int epoch = 0; epoch <= epochs; epoch++)
        {
            Slopes slopes = Backward(net, xs, ys);
            if (!(slopes.Loss <= Limit))
            {
                t.Set("epoch", epoch);
                t.Note($"The loss has passed {(int)Limit} at epoch {epoch}: the steps are throwing the weights further out each time");
                return;
            }
            if (epoch == 0)
            {
                firstLoss = slopes.Loss;
            }
            lastLoss = slopes.Loss;
            silent = slopes.Signal.Count(value => value == 0.0);
            if (epoch % every == 0 || epoch == epochs)
            {
                t.Set("epoch", epoch);
                t.Set("loss x 1000", (int)(slopes.Loss * 1000.0 + 0.5));
                chart.Add("loss", epoch, slopes.Loss);
                ShowSignal(slopes.Signal, bars);
                plane.Path("curve", xs.Select(x => (x, Clamp(net.Predict(x), low, high))), false, "target");
            }
            if (epoch < epochs)
            {
                Update(net, slopes, rate, momentum);
            }
        }

        if (lastLoss > 0.5 * firstLoss && bars.Peek(0) <= Starved)
        {
            t.Note("The loss has hardly moved: almost no error signal reaches the early layers, so they never learn");
        }
        else if (lastLoss > 0.5 * firstLoss)
        {
            t.Note("The loss has hardly moved in these epochs");
        }
        else if (lastLoss < Fitted && silent > 0 && wiring != "plain")
        {
            t.Note($"The curve is fitted. Layers with every unit switched off (the empty bars): {silent} of {depth}. The skip connection carries the signal past them");
        }
        else if (lastLoss < Fitted)
        {
            t.Note("The curve is fitted");
        }
        else
        {
            t.Note("The loss has fallen, but the curve is not fitted yet");
        }
    }
}

// Autoencoder: a network trained to copy its input to its output through a narrow middle layer, so it must invent a short code.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class Autoencoder
{
    /// <summary>An encoder from n inputs to a code of 2 sigmoid neurons and a decoder from the code back to n sigmoid outputs.</summary>
    public sealed class Network
    {
        public readonly double[][] Encoder; // [j][i] connects input i to code neuron j
        public readonly double[] EncoderBiases;
        public readonly double[][] Decoder; // [k][j] connects code neuron j to output k
        public readonly double[] DecoderBiases;

        public Network(int size, int code, Prng prng)
        {
            // Small random weights between -1 and 1: equal weights would stay equal for ever.
            Encoder = new double[code][];
            EncoderBiases = new double[code];
            for (int j = 0; j < code; j++)
            {
                Encoder[j] = new double[size];
                for (int i = 0; i < size; i++)
                {
                    Encoder[j][i] = prng.NextDouble() * 2.0 - 1.0;
                }
                EncoderBiases[j] = prng.NextDouble() * 2.0 - 1.0;
            }
            Decoder = new double[size][];
            DecoderBiases = new double[size];
            for (int k = 0; k < size; k++)
            {
                Decoder[k] = new double[code];
                for (int j = 0; j < code; j++)
                {
                    Decoder[k][j] = prng.NextDouble() * 2.0 - 1.0;
                }
                DecoderBiases[k] = prng.NextDouble() * 2.0 - 1.0;
            }
        }

        /// <summary>The code: each middle neuron outputs the sigmoid of its weighted sum.</summary>
        public double[] Encode(double[] pattern)
        {
            double[] code = new double[Encoder.Length];
            for (int j = 0; j < Encoder.Length; j++)
            {
                double total = EncoderBiases[j];
                for (int i = 0; i < pattern.Length; i++)
                {
                    total += Encoder[j][i] * pattern[i];
                }
                code[j] = Fmath.Sigmoid(total);
            }
            return code;
        }

        /// <summary>The reconstruction: each output neuron's guess, between 0 and 1, that its bit is on.</summary>
        public double[] Decode(double[] code)
        {
            double[] output = new double[Decoder.Length];
            for (int k = 0; k < Decoder.Length; k++)
            {
                double total = DecoderBiases[k];
                for (int j = 0; j < code.Length; j++)
                {
                    total += Decoder[k][j] * code[j];
                }
                output[k] = Fmath.Sigmoid(total);
            }
            return output;
        }

        /// <summary>One step of gradient descent on one pattern: the pattern is both the input and the target.</summary>
        public void Train(double[] pattern, double rate, TracedNet view)
        {
            view.Clear();
            view.Activate(0, pattern);
            double[] code = Encode(pattern);
            view.Activate(1, code);
            double[] output = Decode(code);
            view.Activate(2, output);

            // With sigmoid outputs and cross-entropy loss, each output's error is just output minus target.
            double[] outputErrors = new double[pattern.Length];
            for (int k = 0; k < pattern.Length; k++)
            {
                outputErrors[k] = output[k] - pattern[k];
            }
            view.Error(2, outputErrors);
            // Each code neuron is blamed by every output it feeds, scaled by the slope of its sigmoid.
            double[] codeErrors = new double[code.Length];
            for (int j = 0; j < code.Length; j++)
            {
                double blame = 0.0;
                for (int k = 0; k < output.Length; k++)
                {
                    blame += outputErrors[k] * Decoder[k][j];
                }
                codeErrors[j] = blame * code[j] * (1.0 - code[j]);
            }
            view.Error(1, codeErrors);

            // Update: move every weight against its share of the error.
            for (int k = 0; k < output.Length; k++)
            {
                for (int j = 0; j < code.Length; j++)
                {
                    Decoder[k][j] -= rate * outputErrors[k] * code[j];
                }
                DecoderBiases[k] -= rate * outputErrors[k];
            }
            for (int j = 0; j < code.Length; j++)
            {
                for (int i = 0; i < pattern.Length; i++)
                {
                    Encoder[j][i] -= rate * codeErrors[j] * pattern[i];
                }
                EncoderBiases[j] -= rate * codeErrors[j];
            }
            view.SetWeights(2, Decoder, DecoderBiases);
            view.SetWeights(1, Encoder, EncoderBiases);
        }
    }

    /// <summary>Mean cross-entropy per bit between each pattern and its reconstruction.</summary>
    public static double Loss(Network network, double[][] patterns)
    {
        double total = 0.0;
        foreach (double[] pattern in patterns)
        {
            double[] output = network.Decode(network.Encode(pattern));
            for (int k = 0; k < pattern.Length; k++)
            {
                double guess = Math.Min(Math.Max(output[k], 1e-12), 1.0 - 1e-12); // keep the logarithm finite when the network is certain
                if (pattern[k] == 1.0)
                {
                    total -= Fmath.Log(guess);
                }
                else
                {
                    total -= Fmath.Log(1.0 - guess);
                }
            }
        }
        return total / (patterns.Length * patterns[0].Length);
    }

    /// <summary>Move each pattern's point to its code: where the two middle neurons put it.</summary>
    private static void ShowCodes(Network network, double[][] patterns, TracedPlane codes, List<int> points)
    {
        for (int p = 0; p < patterns.Length; p++)
        {
            double[] code = network.Encode(patterns[p]);
            codes.Move(points[p], code[0], code[1]);
        }
    }

    private static string BitsOf(double[] pattern) => string.Concat(pattern.Select(bit => bit == 1.0 ? "1" : "0"));

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Reconstructed");
        t.Legend("rejected", "Not reconstructed");
        double[][] patterns = input.GetProperty("patterns").EnumerateArray()
            .Select(pattern => pattern.EnumerateArray().Select(bit => bit.GetDouble()).ToArray()).ToArray();
        int size = patterns[0].Length;
        var network = new Network(size, 2, new Prng(input.GetProperty("seed").GetUInt64()));
        List<string> bits = Enumerable.Range(1, size).Select(i => "bit " + i).ToList();
        TracedNet view = t.Net("network", [size, 2, size], bits, bits);
        view.SetWeights(1, network.Encoder, network.EncoderBiases);
        view.SetWeights(2, network.Decoder, network.DecoderBiases);

        // The code space: one point per pattern, at the outputs of the two middle neurons.
        TracedPlane codes = t.Plane("codes", JsonSerializer.SerializeToElement(
            new { x_min = 0, x_max = 1, y_min = 0, y_max = 1, x_label = "code 1", y_label = "code 2" }));
        var points = new List<int>();
        for (int p = 0; p < patterns.Length; p++)
        {
            double[] code = network.Encode(patterns[p]);
            int point = codes.Add(code[0], code[1], BitsOf(patterns[p]));
            codes.Group(point, p);
            points.Add(point);
        }
        TracedPlot chart = t.Plot("loss", ["loss"], "epoch", "cross-entropy per bit");
        chart.Add("loss", 0, Loss(network, patterns));

        int epochs = input.GetProperty("epochs").GetInt32();
        int every = input.GetProperty("every").GetInt32();
        double rate = input.GetProperty("rate").GetDouble();
        for (int epoch = 1; epoch <= epochs; epoch++)
        {
            foreach (double[] pattern in patterns)
            {
                network.Train(pattern, rate, view);
            }
            if (epoch == 1)
            {
                t.Note("Later epochs repeat exactly these steps. From here on only the codes, the weights and the loss are shown");
                view.Clear();
                t.Pause(); // training goes on, but its steps are no longer recorded
            }
            if (epoch % every == 0 || epoch == epochs)
            {
                t.Resume();
                t.Set("epoch", epoch);
                view.SetWeights(1, network.Encoder, network.EncoderBiases);
                view.SetWeights(2, network.Decoder, network.DecoderBiases);
                ShowCodes(network, patterns, codes, points);
                chart.Add("loss", epoch, Loss(network, patterns));
                t.Pause();
            }
        }
        t.Resume();

        // Push each pattern through the trained network: is every bit of the copy on the right side of 1/2?
        TracedGrid reconstruction = t.Table("reconstruction", patterns.Select(BitsOf).ToList(), bits);
        for (int p = 0; p < patterns.Length; p++)
        {
            view.Clear();
            view.Activate(0, patterns[p]);
            double[] code = network.Encode(patterns[p]);
            view.Activate(1, code);
            double[] output = network.Decode(code);
            view.Activate(2, output);
            bool right = true;
            for (int k = 0; k < size; k++)
            {
                reconstruction.SetReal(p, k, output[k]);
                if ((output[k] >= 0.5) != (patterns[p][k] == 1.0))
                {
                    right = false;
                }
            }
            codes.Mark(points[p], right ? "done" : "rejected");
        }
    }
}

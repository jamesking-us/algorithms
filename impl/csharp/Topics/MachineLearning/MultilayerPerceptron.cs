// A multilayer perceptron trained by backpropagation: forward pass, error, backward pass, update.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public readonly record struct Example(double X, double Y, double Target);

/// <summary>Two inputs, one hidden layer of tanh neurons and a single sigmoid output.</summary>
public sealed class Network
{
    // HiddenWeights[j][i] connects input i to hidden neuron j.
    public List<double[]> HiddenWeights { get; } = [];

    public List<double> HiddenBiases { get; } = [];

    public List<double> OutputWeights { get; } = [];

    public double OutputBias { get; private set; }

    public Network(int hidden, Prng prng)
    {
        // Start from random weights between -2 and 2: equal weights would stay equal for ever.
        for (int j = 0; j < hidden; j++)
        {
            double first = prng.NextDouble() * 4.0 - 2.0;
            double second = prng.NextDouble() * 4.0 - 2.0;
            HiddenWeights.Add([first, second]);
            HiddenBiases.Add(prng.NextDouble() * 4.0 - 2.0);
        }
        for (int j = 0; j < hidden; j++)
        {
            OutputWeights.Add(prng.NextDouble() * 4.0 - 2.0);
        }
        OutputBias = prng.NextDouble() * 4.0 - 2.0;
    }

    /// <summary>What each hidden neuron outputs for one input: tanh of its weighted sum.</summary>
    public List<double> HiddenOutputs(double x, double y)
    {
        var outputs = new List<double>();
        for (int j = 0; j < HiddenWeights.Count; j++)
        {
            outputs.Add(Fmath.Tanh(HiddenBiases[j] + HiddenWeights[j][0] * x + HiddenWeights[j][1] * y));
        }
        return outputs;
    }

    /// <summary>The network's answer, between 0 and 1: the sigmoid of the output neuron's weighted sum.</summary>
    public double Output(List<double> hidden)
    {
        double total = OutputBias;
        for (int j = 0; j < hidden.Count; j++)
        {
            total += OutputWeights[j] * hidden[j];
        }
        return Fmath.Sigmoid(total);
    }

    public double Predict(double x, double y) => Output(HiddenOutputs(x, y));

    /// <summary>One step of gradient descent on one example.</summary>
    public void Train(double x, double y, double target, double rate, TracedNet view)
    {
        // Forward pass: compute the output, layer by layer.
        view.Clear();
        view.Activate(0, [x, y]);
        List<double> hidden = HiddenOutputs(x, y);
        view.Activate(1, hidden);
        double output = Output(hidden);
        view.Activate(2, [output]);

        // Backward pass. With a sigmoid output and cross-entropy loss, the output's error is just this.
        double outputError = output - target;
        view.Error(2, [outputError]);
        // Each hidden neuron is blamed in proportion to its weight, scaled by the slope of tanh.
        var hiddenErrors = new List<double>();
        for (int j = 0; j < hidden.Count; j++)
        {
            hiddenErrors.Add(outputError * OutputWeights[j] * (1.0 - hidden[j] * hidden[j]));
        }
        view.Error(1, hiddenErrors);

        // Update: move every weight against its share of the error.
        for (int j = 0; j < hidden.Count; j++)
        {
            OutputWeights[j] -= rate * outputError * hidden[j];
        }
        OutputBias -= rate * outputError;
        view.SetWeights(2, [OutputWeights], [OutputBias]);
        for (int j = 0; j < hidden.Count; j++)
        {
            HiddenWeights[j][0] -= rate * hiddenErrors[j] * x;
            HiddenWeights[j][1] -= rate * hiddenErrors[j] * y;
            HiddenBiases[j] -= rate * hiddenErrors[j];
        }
        view.SetWeights(1, HiddenWeights, HiddenBiases);
    }
}

public static class MultilayerPerceptron
{
    /// <summary>Mean cross-entropy: small when confident and right, large when confident and wrong.</summary>
    public static double Loss(Network network, IReadOnlyList<Example> examples)
    {
        double total = 0.0;
        foreach (Example example in examples)
        {
            double output = network.Predict(example.X, example.Y);
            output = Math.Min(Math.Max(output, 1e-12), 1.0 - 1e-12); // keep the logarithm finite when the network is certain
            if (example.Target == 1)
            {
                total -= Fmath.Log(output);
            }
            else
            {
                total -= Fmath.Log(1.0 - output);
            }
        }
        return total / examples.Count;
    }

    /// <summary>Show where training has got to: the weights, the loss, and the output for every possible input.</summary>
    private static void Report(Network network, IReadOnlyList<Example> examples, int epoch, Tracer t, TracedNet view,
        TracedPlane surface, TracedPlot chart)
    {
        t.Set("epoch", epoch);
        view.SetWeights(1, network.HiddenWeights, network.HiddenBiases);
        view.SetWeights(2, [network.OutputWeights], [network.OutputBias]);
        surface.SetField(25, 25, network.Predict);
        chart.Add("loss", epoch, Loss(network, examples));
    }

    /// <summary>Train for a number of epochs. Every step of the first is shown, then a report every few epochs.</summary>
    public static void Train(Network network, IReadOnlyList<Example> examples, int epochs, double rate, int every,
        Tracer t, TracedNet view, TracedPlane surface, TracedPlot chart)
    {
        Report(network, examples, 0, t, view, surface, chart);
        for (int epoch = 1; epoch <= epochs; epoch++)
        {
            foreach (Example example in examples)
            {
                network.Train(example.X, example.Y, example.Target, rate, view);
            }
            if (epoch == 1)
            {
                t.Note("Later epochs repeat exactly these steps. From here on only the results are shown");
                view.Clear();
                t.Pause(); // training goes on, but its steps are no longer recorded
            }
            if (epoch % every == 0 || epoch == epochs)
            {
                t.Resume();
                Report(network, examples, epoch, t, view, surface, chart);
                t.Pause();
            }
        }
        t.Resume();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        List<Example> examples = input.GetProperty("examples").EnumerateArray()
            .Select(e => new Example(e[0].GetDouble(), e[1].GetDouble(), e[2].GetDouble()))
            .ToList();
        int hidden = input.GetProperty("hidden").GetInt32();
        var network = new Network(hidden, new Prng(input.GetProperty("seed").GetUInt64()));
        TracedNet view = t.Net("network", [2, hidden, 1], ["x", "y"], ["class"]);
        TracedPlane surface = t.Plane("output", input.GetProperty("plane"));
        var points = new List<int>();
        foreach (Example example in examples)
        {
            int point = surface.Add(example.X, example.Y);
            surface.Group(point, (int)example.Target);
            points.Add(point);
        }
        TracedPlot chart = t.Plot("loss", ["loss"], "epoch", "loss");
        Train(network, examples, input.GetProperty("epochs").GetInt32(), input.GetProperty("rate").GetDouble(),
            input.GetProperty("every").GetInt32(), t, view, surface, chart);

        // Ask the trained network about each example in turn.
        for (int k = 0; k < examples.Count; k++)
        {
            Example example = examples[k];
            view.Clear();
            view.Activate(0, [example.X, example.Y]);
            List<double> hiddenValues = network.HiddenOutputs(example.X, example.Y);
            view.Activate(1, hiddenValues);
            double output = network.Output(hiddenValues);
            view.Activate(2, [output]);
            surface.Mark(points[k], (output >= 0.5) == (example.Target == 1) ? "done" : "rejected");
        }
    }
}

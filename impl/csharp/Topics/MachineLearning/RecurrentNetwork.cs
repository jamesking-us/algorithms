// Recurrent network: one small layer of tanh neurons fed its own previous state, unrolled over a sequence and trained by backpropagation through time.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class RecurrentNetwork
{
    /// <summary>
    /// An Elman network: input x, a hidden state h of tanh neurons, and a linear output y.
    /// h(t) = tanh(Wx·x(t) + Wh·h(t-1) + bh) and y(t) = v·h(t) + c, with h(0) = 0.
    /// The same weights are used at every step: the hidden state is what carries the past.
    /// </summary>
    public sealed class Network
    {
        public readonly double[] InputWeights;
        public readonly double[][] RecurrentWeights; // [j][i] connects neuron i at the step before to neuron j now
        public readonly double[] HiddenBiases;
        public readonly double[] OutputWeights;
        public double OutputBias;

        public Network(int hidden, Prng prng)
        {
            // Small random weights between -1 and 1: equal weights would stay equal for ever.
            InputWeights = new double[hidden];
            RecurrentWeights = new double[hidden][];
            HiddenBiases = new double[hidden];
            for (int j = 0; j < hidden; j++)
            {
                InputWeights[j] = prng.NextDouble() * 2.0 - 1.0;
                RecurrentWeights[j] = new double[hidden];
                for (int i = 0; i < hidden; i++)
                {
                    RecurrentWeights[j][i] = prng.NextDouble() * 2.0 - 1.0;
                }
                HiddenBiases[j] = prng.NextDouble() * 2.0 - 1.0;
            }
            OutputWeights = new double[hidden];
            for (int j = 0; j < hidden; j++)
            {
                OutputWeights[j] = prng.NextDouble() * 2.0 - 1.0;
            }
            OutputBias = prng.NextDouble() * 2.0 - 1.0;
        }

        public int Hidden => HiddenBiases.Length;

        /// <summary>The new hidden state from the input and the state one step before.</summary>
        public double[] Step(double x, double[] before)
        {
            double[] state = new double[Hidden];
            for (int j = 0; j < Hidden; j++)
            {
                double total = HiddenBiases[j] + InputWeights[j] * x;
                for (int i = 0; i < before.Length; i++)
                {
                    total += RecurrentWeights[j][i] * before[i];
                }
                state[j] = Fmath.Tanh(total);
            }
            return state;
        }

        public double Output(double[] state)
        {
            double total = OutputBias;
            for (int j = 0; j < state.Length; j++)
            {
                total += OutputWeights[j] * state[j];
            }
            return total;
        }

        /// <summary>The weights into the hidden layer as the picture draws them: from x first, then from each earlier state.</summary>
        public double[][] CellWeights() =>
            Enumerable.Range(0, Hidden).Select(j => RecurrentWeights[j].Prepend(InputWeights[j]).ToArray()).ToArray();
    }

    /// <summary>Half the mean squared difference between output and target over the sequence.</summary>
    public static double Loss(Network network, double[] xs, double[] targets)
    {
        double[] state = new double[network.Hidden];
        double total = 0.0;
        for (int t = 0; t < xs.Length; t++)
        {
            state = network.Step(xs[t], state);
            double difference = network.Output(state) - targets[t];
            total += 0.5 * difference * difference;
        }
        return total / xs.Length;
    }

    /// <summary>Runs the network over the sequence and back again, showing each step on the picture and the tables.</summary>
    /// <param name="sequence">Rows: input, target, output, error; one column per step.</param>
    /// <param name="states">One row per hidden neuron; column 0 is the starting state.</param>
    public sealed class Trainer(Network network, TracedNet view, TracedGrid sequence, TracedGrid states)
    {
        /// <summary>Unroll the network over the sequence. Returns the hidden states, h(0) first, and the outputs.</summary>
        public (List<double[]> History, List<double> Outputs) Forward()
        {
            int hidden = network.Hidden;
            var history = new List<double[]> { new double[hidden] };
            var outputs = new List<double>();
            for (int t = 0; t < sequence.Cols; t++)
            {
                double x = sequence.GetReal(0, t);
                view.Activate(0, history[t].Prepend(x));
                double[] state = network.Step(x, history[t]);
                view.Activate(1, state);
                for (int j = 0; j < hidden; j++)
                {
                    states.SetReal(j, t + 1, state[j]);
                }
                double y = network.Output(state);
                view.Activate(2, [y]);
                sequence.SetReal(2, t, y);
                history.Add(state);
                outputs.Add(y);
            }
            return (history, outputs);
        }

        /// <summary>
        /// Backpropagation through time: walk the steps in reverse, passing blame from each state to the one before.
        /// The blame stops at the start of every chunk of <paramref name="chunk"/> steps (truncated backpropagation),
        /// so no weight is ever changed to help an output more than chunk - 1 steps later.
        /// </summary>
        public void Backward(List<double[]> history, List<double> outputs, double[] targets, double rate, int chunk)
        {
            int hidden = network.Hidden;
            int steps = sequence.Cols;
            double[] inputSlope = new double[hidden];
            double[][] recurrentSlope = Enumerable.Range(0, hidden).Select(_ => new double[hidden]).ToArray();
            double[] biasSlope = new double[hidden];
            double[] outputSlope = new double[hidden];
            double outputBiasSlope = 0.0;
            double[] carried = new double[hidden]; // the blame passed back to h(t) from step t + 1
            for (int t = steps - 1; t >= 0; t--)
            {
                double error = outputs[t] - targets[t];
                sequence.SetReal(3, t, error);
                view.Error(2, [error]);
                double[] state = history[t + 1];
                double[] before = history[t];
                // Blame on each neuron's weighted sum: from the output now, plus from the future, times the slope of tanh.
                double[] blame = new double[hidden];
                for (int j = 0; j < hidden; j++)
                {
                    blame[j] = (network.OutputWeights[j] * error + carried[j]) * (1.0 - state[j] * state[j]);
                }
                view.Error(1, blame);
                for (int j = 0; j < hidden; j++)
                {
                    outputSlope[j] += error * state[j];
                    inputSlope[j] += blame[j] * sequence.RealValue(0, t);
                    for (int i = 0; i < hidden; i++)
                    {
                        recurrentSlope[j][i] += blame[j] * before[i];
                    }
                    biasSlope[j] += blame[j];
                }
                outputBiasSlope += error;
                // Pass the blame back to the state one step earlier, unless this step starts a chunk.
                carried = new double[hidden];
                if (t % chunk != 0)
                {
                    for (int i = 0; i < hidden; i++)
                    {
                        double total = 0.0;
                        for (int j = 0; j < hidden; j++)
                        {
                            total += network.RecurrentWeights[j][i] * blame[j];
                        }
                        carried[i] = total;
                    }
                }
                double xBlame = 0.0;
                for (int j = 0; j < hidden; j++)
                {
                    xBlame += network.InputWeights[j] * blame[j];
                }
                view.Error(0, carried.Prepend(xBlame));
            }

            // Update: every weight moves against the average of its slopes over the sequence.
            double scale = rate / steps;
            for (int j = 0; j < hidden; j++)
            {
                network.OutputWeights[j] -= scale * outputSlope[j];
                network.InputWeights[j] -= scale * inputSlope[j];
                for (int i = 0; i < hidden; i++)
                {
                    network.RecurrentWeights[j][i] -= scale * recurrentSlope[j][i];
                }
                network.HiddenBiases[j] -= scale * biasSlope[j];
            }
            network.OutputBias -= scale * outputBiasSlope;
            view.SetWeights(1, network.CellWeights(), network.HiddenBiases);
            view.SetWeights(2, [network.OutputWeights], [network.OutputBias]);
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        // The sequence is a table: the inputs in row 0, the targets in row 1, and rows for the outputs and errors.
        TracedGrid sequence = t.Grid("sequence", input.GetProperty("sequence"));
        double[] xs = Enumerable.Range(0, sequence.Cols).Select(k => sequence.RealValue(0, k)).ToArray();
        double[] targets = Enumerable.Range(0, sequence.Cols).Select(k => sequence.RealValue(1, k)).ToArray();
        int hidden = input.GetProperty("hidden").GetInt32();
        int chunk = input.GetProperty("chunk").GetInt32();
        var network = new Network(hidden, new Prng(input.GetProperty("seed").GetUInt64()));

        List<string> neurons = Enumerable.Range(1, hidden).Select(j => "h" + j).ToList();
        TracedGrid states = t.Table("hidden state", neurons, Enumerable.Range(0, xs.Length + 1).Select(k => k.ToString()).ToList());
        for (int j = 0; j < hidden; j++)
        {
            states.SetReal(j, 0, 0.0);
        }
        TracedNet view = t.Net("network", [1 + hidden, hidden, 1], neurons.Select(name => name + " before").Prepend("x"), ["y"]);
        view.SetWeights(1, network.CellWeights(), network.HiddenBiases);
        view.SetWeights(2, [network.OutputWeights], [network.OutputBias]);
        TracedPlot chart = t.Plot("loss", ["loss"], "epoch", "loss");
        t.Set("chunk", chunk);
        var trainer = new Trainer(network, view, sequence, states);

        int epochs = input.GetProperty("epochs").GetInt32();
        int every = input.GetProperty("every").GetInt32();
        double rate = input.GetProperty("rate").GetDouble();
        chart.Add("loss", 0, Loss(network, xs, targets));
        for (int epoch = 1; epoch <= epochs; epoch++)
        {
            t.Set("epoch", epoch);
            var (history, outputs) = trainer.Forward();
            trainer.Backward(history, outputs, targets, rate, chunk);
            if (epoch == 1)
            {
                t.Note("Later epochs repeat exactly these steps. From here on only the loss and the weights are shown");
                view.Clear();
                t.Pause(); // training goes on, but its steps are no longer recorded
            }
            if (epoch % every == 0 || epoch == epochs)
            {
                t.Resume();
                t.Set("epoch", epoch);
                view.SetWeights(1, network.CellWeights(), network.HiddenBiases);
                view.SetWeights(2, [network.OutputWeights], [network.OutputBias]);
                chart.Add("loss", epoch, Loss(network, xs, targets));
                t.Pause();
            }
        }
        t.Resume();

        // Run the trained network over the sequence once more and compare its outputs with the targets.
        view.Clear();
        List<double> final = trainer.Forward().Outputs;
        for (int k = 0; k < xs.Length; k++)
        {
            double error = final[k] - targets[k];
            sequence.SetReal(3, k, error);
            sequence.Mark(2, k, Math.Abs(error) < 0.25 ? "done" : "rejected");
        }
    }
}

// Model merging and task vectors: combine two fine-tuned copies of one model by doing arithmetic on their weights.
//
// A small network with two outputs ("heads", one per task) is first trained on a general task: the base. One copy
// is fine-tuned on task A, which trains head A and the shared hidden layer; another copy on task B. A task vector is
// what fine-tuning added: fine-tuned weights minus base weights. Merging adds both task vectors to the base, scaled
// by one number; scaling by one half is the plain average of the two copies. Without a shared base there are no task
// vectors, and the plain average of two separately trained networks is tried instead.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class ModelMerging
{
    /// <summary>The tasks: which points of the square from -1 to 1 are class 1.</summary>
    public static int Label(string rule, double x, double y) => rule switch
    {
        "band" => -0.4 < x && x < 0.4 ? 1 : 0,
        "stripe" => -0.4 < y && y < 0.4 ? 1 : 0,
        "circle" => x * x + y * y < 0.45 ? 1 : 0,
        "cross" => x * y > 0.0 ? 1 : 0,
        _ => x > -0.2 && y > -0.2 ? 1 : 0, // "corner"
    };

    public static List<double[]> MakePoints(Prng prng, int count)
    {
        var points = new List<double[]>();
        for (int n = 0; n < count; n++)
        {
            double x = prng.NextDouble() * 2.0 - 1.0;
            double y = prng.NextDouble() * 2.0 - 1.0;
            points.Add([x, y]);
        }
        return points;
    }

    /// <summary>Two inputs, `hidden` tanh neurons, two sigmoid outputs. All the weights are kept in one flat list,
    /// in order: the hidden weights (from x, from y) for each neuron, the hidden biases, head 0's weights, head 1's
    /// weights, and the two head biases. Merging is arithmetic on such lists.</summary>
    public sealed class Model(int hidden, double[] weights)
    {
        public int Hidden { get; } = hidden;
        public double[] Weights { get; } = weights;

        /// <summary>Where the weight from hidden neuron j to a head is kept.</summary>
        public int HeadWeight(int head, int j) => 3 * Hidden + head * Hidden + j;

        public int HeadBias(int head) => 5 * Hidden + head;

        public double[] HiddenOutputs(double x, double y)
        {
            var values = new double[Hidden];
            for (int j = 0; j < Hidden; j++)
            {
                values[j] = Fmath.Tanh(Weights[2 * Hidden + j] + Weights[2 * j] * x + Weights[2 * j + 1] * y);
            }
            return values;
        }

        /// <summary>The probability a head gives to class 1.</summary>
        public double Output(int head, double x, double y)
        {
            double[] values = HiddenOutputs(x, y);
            double total = Weights[HeadBias(head)];
            for (int j = 0; j < Hidden; j++)
            {
                total += Weights[HeadWeight(head, j)] * values[j];
            }
            return Fmath.Sigmoid(total);
        }
    }

    /// <summary>Weights drawn evenly from -scale to scale, biases at zero.</summary>
    public static Model RandomModel(int hidden, double scale, Prng prng)
    {
        var weights = new double[5 * hidden + 2];
        for (int k = 0; k < 2 * hidden; k++)
        {
            weights[k] = (prng.NextDouble() * 2.0 - 1.0) * scale;
        }
        for (int k = 3 * hidden; k < 5 * hidden; k++)
        {
            weights[k] = (prng.NextDouble() * 2.0 - 1.0) * scale;
        }
        return new Model(hidden, weights);
    }

    /// <summary>A copy trained by full-batch gradient descent on the cross-entropy of the heads listed. A head not
    /// listed is not trained, but it still sees the hidden layer change under it.</summary>
    public static Model Trained(Model model, List<double[]> points, List<string> rules, int[] heads, int epochs,
        double rate)
    {
        var copy = new Model(model.Hidden, (double[])model.Weights.Clone());
        int h = copy.Hidden;
        double[] w = copy.Weights;
        for (int epoch = 0; epoch < epochs; epoch++)
        {
            var slopes = new double[w.Length];
            foreach (double[] point in points)
            {
                double x = point[0];
                double y = point[1];
                double[] values = copy.HiddenOutputs(x, y);
                var back = new double[h];
                foreach (int head in heads)
                {
                    double total = w[copy.HeadBias(head)];
                    for (int j = 0; j < h; j++)
                    {
                        total += w[copy.HeadWeight(head, j)] * values[j];
                    }
                    double error = Fmath.Sigmoid(total) - Label(rules[head], x, y);
                    slopes[copy.HeadBias(head)] += error;
                    for (int j = 0; j < h; j++)
                    {
                        slopes[copy.HeadWeight(head, j)] += error * values[j];
                        back[j] += error * w[copy.HeadWeight(head, j)];
                    }
                }
                for (int j = 0; j < h; j++)
                {
                    double signal = back[j] * (1.0 - values[j] * values[j]);
                    slopes[2 * j] += signal * x;
                    slopes[2 * j + 1] += signal * y;
                    slopes[2 * h + j] += signal;
                }
            }
            for (int k = 0; k < w.Length; k++)
            {
                w[k] -= rate * slopes[k] / points.Count;
            }
        }
        return copy;
    }

    public static int Accuracy(Model model, int head, string rule, List<double[]> points)
    {
        int right = 0;
        foreach (double[] point in points)
        {
            if ((model.Output(head, point[0], point[1]) >= 0.5) == (Label(rule, point[0], point[1]) == 1))
            {
                right++;
            }
        }
        return 100 * right / points.Count;
    }

    /// <summary>base + scale · ((a - base) + (b - base)): both task vectors added to the base.</summary>
    public static Model Combined(Model baseModel, Model a, Model b, double scale)
    {
        var weights = new double[baseModel.Weights.Length];
        for (int k = 0; k < weights.Length; k++)
        {
            weights[k] = baseModel.Weights[k] +
                scale * ((a.Weights[k] - baseModel.Weights[k]) + (b.Weights[k] - baseModel.Weights[k]));
        }
        return new Model(baseModel.Hidden, weights);
    }

    public static Model Averaged(Model a, Model b) =>
        new(a.Hidden, Enumerable.Range(0, a.Weights.Length).Select(k => (a.Weights[k] + b.Weights[k]) / 2.0).ToArray());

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

    /// <summary>A non-negative number as text with two decimals, the same in every language.</summary>
    public static string TwoPlaces(double x)
    {
        int hundredths = (int)(x * 100.0 + 0.5);
        return $"{hundredths / 100}.{hundredths / 10 % 10}{hundredths % 10}";
    }

    /// <summary>The cosine of the angle between the two task vectors: 0 when they change unrelated
    /// weights.</summary>
    public static double Cosine(Model baseModel, Model a, Model b)
    {
        double dot = 0.0;
        double lengthA = 0.0;
        double lengthB = 0.0;
        for (int k = 0; k < baseModel.Weights.Length; k++)
        {
            double da = a.Weights[k] - baseModel.Weights[k];
            double db = b.Weights[k] - baseModel.Weights[k];
            dot += da * db;
            lengthA += da * da;
            lengthB += db * db;
        }
        if (lengthA == 0.0 || lengthB == 0.0)
        {
            return 0.0;
        }
        return dot / (SquareRoot(lengthA) * SquareRoot(lengthB));
    }

    /// <summary>The table of models and the two planes, each showing one head's output over the square.</summary>
    private sealed class Board
    {
        private readonly List<string> _tasks;
        private readonly List<double[]> _test;
        private readonly List<TracedPlane> _planes = [];

        public TracedGrid Table { get; }

        public Board(Tracer t, List<string> rows, List<string> tasks, List<double[]> training, List<double[]> test,
            JsonElement spec)
        {
            _tasks = tasks;
            _test = test;
            Table = t.Table("models", rows, [$"task A ({tasks[0]}) %", $"task B ({tasks[1]}) %"]);
            for (int head = 0; head < 2; head++)
            {
                TracedPlane plane = t.Plane($"task {"AB"[head]}: {tasks[head]}", spec);
                foreach (double[] point in training)
                {
                    int dot = plane.Add(point[0], point[1]);
                    plane.Group(dot, Label(tasks[head], point[0], point[1]));
                }
                _planes.Add(plane);
            }
        }

        /// <summary>Draw both heads' outputs and fill the model's row with its test accuracy on each task.</summary>
        public int[] Show(Model model, int row)
        {
            var scores = new int[2];
            for (int head = 0; head < 2; head++)
            {
                int which = head;
                _planes[head].SetField(21, 21, (x, y) => model.Output(which, x, y), false, 0.0, 1.0);
                int score = Accuracy(model, head, _tasks[head], _test);
                Table.Set(row, head, score);
                scores[head] = score;
            }
            return scores;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        List<double[]> training = MakePoints(prng, input.GetProperty("train").GetInt32());
        List<double[]> test = MakePoints(prng, input.GetProperty("test").GetInt32());
        int hidden = input.GetProperty("hidden").GetInt32();
        double scale = input.GetProperty("scale").GetDouble();
        double rate = input.GetProperty("rate").GetDouble();
        List<string> general = input.GetProperty("pretrain").EnumerateArray().Select(v => v.GetString()!).ToList();
        List<string> tasks = input.GetProperty("tasks").EnumerateArray().Select(v => v.GetString()!).ToList();
        bool shared = input.GetProperty("shared_base").GetBoolean();
        int pretrainEpochs = input.GetProperty("pretrain_epochs").GetInt32();
        int tuneEpochs = input.GetProperty("tune_epochs").GetInt32();
        t.Legend("done", "Merged model");
        t.Legend("rejected", "Merge failed");

        if (!shared)
        {
            var board = new Board(t, ["start 1, general", "start 2, general", "1 tuned on A", "2 tuned on B", "average"],
                tasks, training, test, input.GetProperty("plane"));
            Model first = Trained(RandomModel(hidden, scale, prng), training, general, [0, 1], pretrainEpochs, rate);
            board.Show(first, 0);
            Model second = Trained(RandomModel(hidden, scale, prng), training, general, [0, 1], pretrainEpochs, rate);
            board.Show(second, 1);
            t.Note($"Two networks trained on the same general task ({general[0]} and {general[1]}) from different random starts");
            Model tunedA = Trained(first, training, tasks, [0], tuneEpochs, rate);
            int bestA = board.Show(tunedA, 2)[0];
            Model tunedB = Trained(second, training, tasks, [1], tuneEpochs, rate);
            int bestB = board.Show(tunedB, 3)[1];
            int[] merged = board.Show(Averaged(tunedA, tunedB), 4);
            if (merged[0] < bestA - 10)
            {
                board.Table.Mark(4, 0, "rejected");
            }
            if (merged[1] < bestB - 10)
            {
                board.Table.Mark(4, 1, "rejected");
            }
            t.Note($"Averaging their weights gives {merged[0]}% on task A and {merged[1]}% on task B, against {bestA}% and {bestB}% for the two tuned networks: hidden neuron 3 of one network has nothing to do with neuron 3 of the other, so their average is neither");
            return;
        }

        var shown = new Board(t, ["base", "tuned on A", "tuned on B", "average", "task arithmetic"], tasks, training,
            test, input.GetProperty("plane"));
        Model baseModel = Trained(RandomModel(hidden, scale, prng), training, general, [0, 1], pretrainEpochs, rate);
        shown.Show(baseModel, 0);
        t.Note($"The base: both heads trained on a general task ({general[0]} and {general[1]}) for {pretrainEpochs} epochs");
        Model tunedOnA = Trained(baseModel, training, tasks, [0], tuneEpochs, rate);
        int bestOnA = shown.Show(tunedOnA, 1)[0];
        t.Note($"A copy fine-tuned on task A only ({tasks[0]}): {bestOnA}% on it");
        Model tunedOnB = Trained(baseModel, training, tasks, [1], tuneEpochs, rate);
        int bestOnB = shown.Show(tunedOnB, 2)[1];
        t.Note($"Another copy fine-tuned on task B only ({tasks[1]}): {bestOnB}% on it");
        t.Set("cosine of task vectors", Cosine(baseModel, tunedOnA, tunedOnB));

        TracedPlot chart = t.Plot("scaled task vectors", ["task A", "task B"], "scale", "test accuracy %", yMin: 0, yMax: 100);
        chart.Reference("tuned on A", bestOnA);
        chart.Reference("tuned on B", bestOnB);
        // The scale is chosen by accuracy on the training points; the test points are kept for judging the result.
        double chosen = 0.0;
        int chosenFit = -1;
        foreach (JsonElement value in input.GetProperty("scales").EnumerateArray())
        {
            double scaling = value.GetDouble();
            Model model = Combined(baseModel, tunedOnA, tunedOnB, scaling);
            chart.Add("task A", scaling, Accuracy(model, 0, tasks[0], test));
            chart.Add("task B", scaling, Accuracy(model, 1, tasks[1], test));
            int fit = Accuracy(model, 0, tasks[0], training) + Accuracy(model, 1, tasks[1], training);
            if (fit > chosenFit)
            {
                chosenFit = fit;
                chosen = scaling;
            }
        }
        int[] average = shown.Show(Combined(baseModel, tunedOnA, tunedOnB, 0.5), 3);
        t.Note($"The average of the two copies is the base plus half of each task vector: {average[0]}% and {average[1]}%");
        t.Set("chosen scale", chosen);
        int[] result = shown.Show(Combined(baseModel, tunedOnA, tunedOnB, chosen), 4);
        int worst = Math.Min(result[0] - bestOnA, result[1] - bestOnB);
        for (int head = 0; head < 2; head++)
        {
            shown.Table.Mark(4, head, worst >= -5 ? "done" : "rejected");
        }
        if (worst >= -5)
        {
            t.Note($"Base + {TwoPlaces(chosen)} x (both task vectors), the scale picked on the training points: {result[0]}% and {result[1]}%, within 5 points of each fine-tuned copy on its own task, in one set of weights");
        }
        else
        {
            t.Note($"Base + {TwoPlaces(chosen)} x (both task vectors): {result[0]}% and {result[1]}%. Both tasks pull on the same hidden neurons, and the merge costs up to {-worst} points against the fine-tuned copies");
        }
    }
}

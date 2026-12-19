// Sparse autoencoder: find the features hidden in a layer's activations by learning a wider, sparser code for them.
//
// The activations here are made the way `machine-learning/superposition` stores them: five features, rarely on
// together, each written along its own fixed direction of a plane. The autoencoder sees only the 2-d points. It
// has more hidden units than the plane has dimensions, f = ReLU(E·x + b), and rebuilds x' = D·f. Training
// minimises the squared error plus `penalty` times the sum of the units' outputs (an L1 penalty), with every
// column of D kept one unit long. With the right penalty the columns of D turn to the hidden directions.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class SparseAutoencoder
{
    /// <summary>A unit's dot is drawn this far along its direction, inside the ring of feature labels.</summary>
    private const double Radius = 0.6;

    /// <summary>A unit within about 8 degrees of a feature's direction (cosine 0.99) has found it.</summary>
    public const double Match = 0.99;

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

    /// <summary>A unit vector for each angle, given in degrees.</summary>
    public static double[][] FeatureDirections(JsonElement angles)
    {
        var directions = new List<double[]>();
        foreach (JsonElement degrees in angles.EnumerateArray())
        {
            double turn = degrees.GetDouble() * Fmath.Pi / 180.0;
            directions.Add([Fmath.Cos(turn), Fmath.Sin(turn)]);
        }
        return directions.ToArray();
    }

    /// <summary>Each feature is off with probability `sparsity`, otherwise uniform in [0, 1); the point is
    /// their weighted sum.</summary>
    public static double[][] MakeActivations(Prng prng, int count, double[][] directions, double sparsity)
    {
        double[][] points = new double[count][];
        for (int n = 0; n < count; n++)
        {
            double x = 0.0;
            double y = 0.0;
            foreach (double[] direction in directions)
            {
                double value = prng.NextDouble();
                double keep = prng.NextDouble();
                if (keep >= sparsity)
                {
                    x += value * direction[0];
                    y += value * direction[1];
                }
            }
            points[n] = [x, y];
        }
        return points;
    }

    /// <summary>`units` hidden ReLU units between two numbers in and two numbers out.</summary>
    public sealed class Autoencoder
    {
        /// <summary>One direction per unit, kept one unit long.</summary>
        public double[][] Decoder { get; }
        public double[][] Encoder { get; }
        public double[] Bias { get; }

        public Autoencoder(int units, Prng prng)
        {
            Decoder = new double[units][];
            Encoder = new double[units][];
            for (int j = 0; j < units; j++)
            {
                double x = prng.NextGaussian();
                double y = prng.NextGaussian();
                double length = SquareRoot(x * x + y * y);
                Decoder[j] = length > 0.0 ? [x / length, y / length] : [1.0, 0.0];
                // Each unit starts by reading along the direction it writes.
                Encoder[j] = [Decoder[j][0], Decoder[j][1]];
            }
            Bias = new double[units];
        }

        /// <summary>f = ReLU(E·x + b): how strongly each unit fires on this point.</summary>
        public double[] Encode(double[] point)
        {
            double[] code = new double[Bias.Length];
            for (int j = 0; j < Bias.Length; j++)
            {
                double total = Bias[j] + Encoder[j][0] * point[0] + Encoder[j][1] * point[1];
                code[j] = total > 0.0 ? total : 0.0;
            }
            return code;
        }

        /// <summary>x' = D·f: every firing unit adds its direction, scaled by how strongly it fires.</summary>
        public double[] Decode(double[] code)
        {
            double x = 0.0;
            double y = 0.0;
            for (int j = 0; j < code.Length; j++)
            {
                x += code[j] * Decoder[j][0];
                y += code[j] * Decoder[j][1];
            }
            return [x, y];
        }

        /// <summary>One step of gradient descent on squared error + penalty · (sum of the code), over all the
        /// points.</summary>
        public void Step(double[][] points, double penalty, double rate)
        {
            int units = Bias.Length;
            double[][] encoderSlope = new double[units][];
            double[][] decoderSlope = new double[units][];
            for (int j = 0; j < units; j++)
            {
                encoderSlope[j] = new double[2];
                decoderSlope[j] = new double[2];
            }
            double[] biasSlope = new double[units];
            foreach (double[] point in points)
            {
                double[] code = Encode(point);
                double[] rebuilt = Decode(code);
                double errorX = 2.0 * (rebuilt[0] - point[0]);
                double errorY = 2.0 * (rebuilt[1] - point[1]);
                for (int j = 0; j < units; j++)
                {
                    if (code[j] > 0.0)
                    {
                        decoderSlope[j][0] += errorX * code[j];
                        decoderSlope[j][1] += errorY * code[j];
                        // The penalty pulls every firing unit down by the same amount, however strongly it fires.
                        double back = errorX * Decoder[j][0] + errorY * Decoder[j][1] + penalty;
                        encoderSlope[j][0] += back * point[0];
                        encoderSlope[j][1] += back * point[1];
                        biasSlope[j] += back;
                    }
                }
            }
            int count = points.Length;
            for (int j = 0; j < units; j++)
            {
                Encoder[j][0] -= rate * encoderSlope[j][0] / count;
                Encoder[j][1] -= rate * encoderSlope[j][1] / count;
                Bias[j] -= rate * biasSlope[j] / count;
                double x = Decoder[j][0] - rate * decoderSlope[j][0] / count;
                double y = Decoder[j][1] - rate * decoderSlope[j][1] / count;
                // Without this a unit could dodge the penalty by firing weakly and writing with a long direction.
                double length = SquareRoot(x * x + y * y);
                if (length > 0.0)
                {
                    Decoder[j] = [x / length, y / length];
                }
            }
        }
    }

    /// <summary>What the autoencoder does on the points: how well it rebuilds them and how many units it
    /// uses.</summary>
    public sealed class Measures
    {
        /// <summary>The number of points each unit fires on.</summary>
        public int[] Fired { get; }

        /// <summary>Mean squared distance between a point and its rebuilt copy.</summary>
        public double Error { get; }

        /// <summary>Mean number of units firing on a point.</summary>
        public double Active { get; }

        public Measures(Autoencoder model, double[][] points)
        {
            int units = model.Bias.Length;
            Fired = new int[units];
            double error = 0.0;
            int active = 0;
            foreach (double[] point in points)
            {
                double[] code = model.Encode(point);
                double[] rebuilt = model.Decode(code);
                error += (rebuilt[0] - point[0]) * (rebuilt[0] - point[0]) + (rebuilt[1] - point[1]) * (rebuilt[1] - point[1]);
                for (int j = 0; j < units; j++)
                {
                    if (code[j] > 0.0)
                    {
                        Fired[j]++;
                        active++;
                    }
                }
            }
            Error = error / points.Length;
            Active = (double)active / points.Length;
        }
    }

    /// <summary>The cosine of the angle between two unit vectors.</summary>
    public static double Cosine(double[] a, double[] b) => a[0] * b[0] + a[1] * b[1];

    /// <summary>The feature whose direction is closest to this unit's (the largest cosine; the first one on a
    /// tie).</summary>
    public static int NearestFeature(double[] direction, double[][] features)
    {
        int best = 0;
        for (int i = 1; i < features.Length; i++)
        {
            if (Cosine(direction, features[i]) > Cosine(direction, features[best]))
            {
                best = i;
            }
        }
        return best;
    }

    /// <summary>A share as a whole percentage, rounded half away from zero.</summary>
    public static int Percent(double share)
    {
        double scaled = share * 100.0;
        return scaled >= 0.0 ? (int)(scaled + 0.5) : -(int)(-scaled + 0.5);
    }

    /// <summary>Most of the movement is early: show every `every` epochs for the first ten times, then a tenth
    /// as often.</summary>
    public static bool IsShown(int epoch, int every, int epochs)
    {
        if (epoch == epochs)
        {
            return true;
        }
        if (epoch <= 10 * every)
        {
            return epoch % every == 0;
        }
        return epoch % (10 * every) == 0;
    }

    /// <summary>Move each unit's dot to where its direction points now.</summary>
    private static void Draw(Autoencoder model, TracedPlane plane, List<int> dots)
    {
        for (int j = 0; j < dots.Count; j++)
        {
            plane.Move(dots[j], Radius * model.Decoder[j][0], Radius * model.Decoder[j][1]);
        }
    }

    /// <summary>Fill the table of units; return how many features were found and how many units never
    /// fire.</summary>
    private static (int Found, int Dead) Report(Autoencoder model, Measures measures, double[][] features,
        List<string> names, int count, TracedGrid table, TracedPlane plane, List<int> dots)
    {
        bool[] found = new bool[features.Length];
        int dead = 0;
        for (int j = 0; j < dots.Count; j++)
        {
            int nearest = NearestFeature(model.Decoder[j], features);
            double closeness = Cosine(model.Decoder[j], features[nearest]);
            table.SetText(j, 0, names[nearest]);
            table.Set(j, 1, Percent(closeness));
            table.Set(j, 2, Percent((double)measures.Fired[j] / count));
            if (measures.Fired[j] == 0)
            {
                dead++;
                table.Mark(j, 2, "target");
                plane.Mark(dots[j], "target");
            }
            else if (closeness >= Match)
            {
                found[nearest] = true;
                table.Mark(j, 0, "done");
                plane.Mark(dots[j], "done");
            }
        }
        return (found.Count(hit => hit), dead);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        List<string> names = input.GetProperty("names").EnumerateArray().Select(name => name.GetString()!).ToList();
        double[][] features = FeatureDirections(input.GetProperty("angles"));
        int units = input.GetProperty("units").GetInt32();
        double penalty = input.GetProperty("penalty").GetDouble();
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        double[][] points = MakeActivations(prng, input.GetProperty("examples").GetInt32(), features,
            input.GetProperty("sparsity").GetDouble());
        var model = new Autoencoder(units, prng);
        t.Legend("done", "On a feature's direction");
        t.Legend("target", "Dead unit");

        TracedPlane plane = t.Plane("directions", input.GetProperty("plane"));
        for (int i = 0; i < features.Length; i++)
        {
            plane.Add(features[i][0], features[i][1], names[i], "diamond");
            plane.Path(names[i], [(0.0, 0.0), (features[i][0], features[i][1])]);
        }
        var dots = new List<int>();
        for (int j = 0; j < units; j++)
        {
            dots.Add(plane.Add(Radius * model.Decoder[j][0], Radius * model.Decoder[j][1], $"u{j + 1}"));
        }
        TracedPlot errorChart = t.Plot("error", ["error"], "epoch", "reconstruction error");
        TracedPlot activeChart = t.Plot("active", ["active"], "epoch", "units firing per point");
        t.Set("penalty", penalty);
        t.Set("epoch", 0);
        var measures = new Measures(model, points);
        errorChart.Add("error", 0, measures.Error);
        activeChart.Add("active", 0, measures.Active);

        int epochs = input.GetProperty("epochs").GetInt32();
        int every = input.GetProperty("every").GetInt32();
        double rate = input.GetProperty("rate").GetDouble();
        for (int epoch = 1; epoch <= epochs; epoch++)
        {
            model.Step(points, penalty, rate);
            if (IsShown(epoch, every, epochs))
            {
                t.Set("epoch", epoch);
                Draw(model, plane, dots);
                measures = new Measures(model, points);
                errorChart.Add("error", epoch, measures.Error);
                activeChart.Add("active", epoch, measures.Active);
            }
        }

        TracedGrid table = t.Table("units", Enumerable.Range(1, units).Select(j => $"u{j}").ToList(),
            ["nearest", "cosine %", "fires %"]);
        (int found, int dead) = Report(model, measures, features, names, points.Length, table, plane, dots);
        t.Set("features found", found);
        t.Set("dead units", dead);
        if (dead == units)
        {
            t.Note("Every unit is dead: none fires on any point, so every point is rebuilt as the origin");
        }
        else if (penalty == 0.0)
        {
            t.Note("With no penalty, nothing asks the code to be sparse and nothing ties a unit to one feature");
        }
        else if (found == features.Length)
        {
            t.Note($"All {found} hidden directions are found, each by a unit of its own");
        }
        else if (units < features.Length)
        {
            t.Note($"{units} units cannot give {features.Length} features a direction each. Features found: {found}; the other units sit between features or never fire");
        }
        else
        {
            t.Note($"{found} of {features.Length} hidden directions are found; {dead} of {units} units are dead");
        }
    }
}

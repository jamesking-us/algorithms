// Weight quantization: store each real weight as a small whole number (a code) with one shared scale and zero point, and see what the rounding costs.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class Quantization
{
    private const int FloatBits = 32; // the size of one weight before quantization

    /// <summary>
    /// The scale (the real distance between neighbouring codes) and the zero point (the code that stands for 0.0).
    /// The codes 0 to 2^bits - 1 are spread evenly from the smallest weight to the largest. The range
    /// is stretched to include 0.0 first, so that zero keeps an exact code.
    /// </summary>
    public static (double Scale, int ZeroPoint) Calibrate(double[] weights, int bits)
    {
        int levels = (1 << bits) - 1;
        double low = 0.0;
        double high = 0.0;
        foreach (double w in weights)
        {
            if (w < low)
            {
                low = w;
            }
            if (w > high)
            {
                high = w;
            }
        }
        double scale = (high - low) / levels;
        if (scale == 0.0)
        {
            scale = 1.0; // every weight is 0: any scale will do
        }
        int zeroPoint = (int)Math.Floor(-low / scale + 0.5);
        return (scale, zeroPoint);
    }

    /// <summary>The code nearest to the weight, kept inside the range of codes.</summary>
    public static int Quantize(double w, double scale, int zeroPoint, int bits)
    {
        int levels = (1 << bits) - 1;
        int code = (int)Math.Floor(w / scale + 0.5) + zeroPoint;
        return Math.Max(0, Math.Min(levels, code));
    }

    /// <summary>The real number a code stands for.</summary>
    public static double Dequantize(int code, double scale, int zeroPoint) => (code - zeroPoint) * scale;

    /// <summary>A linear model with one output: the weighted sum of the inputs.</summary>
    public static double Output(double[] weights, double[] x)
    {
        double total = 0.0;
        for (int i = 0; i < weights.Length; i++)
        {
            total += weights[i] * x[i];
        }
        return total;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("pivot", "Sign of the output flipped");
        TracedGrid table = t.Grid("weights", input.GetProperty("weights"));
        int n = table.Cols;
        double[] weights = Enumerable.Range(0, n).Select(i => table.RealValue(0, i)).ToArray();
        List<double[]> inputs = input.GetProperty("inputs").EnumerateArray()
            .Select(row => row.EnumerateArray().Select(value => value.GetDouble()).ToArray()).ToList();
        List<int> widths = input.GetProperty("bits").EnumerateArray().Select(bits => bits.GetInt32()).ToList();
        List<string> names = widths.Select(bits => bits + "-bit").ToList();
        TracedGrid outputs = t.Table("outputs", inputs.Select((_, j) => "x" + (j + 1)).ToList(), ["float", .. names]);
        TracedPlot chart = t.Plot("rounding error", names, "weight", "absolute error");

        t.Set("memory (bits)", FloatBits * n);
        double[] exact = inputs.Select(x => Output(weights, x)).ToArray();
        for (int j = 0; j < inputs.Count; j++)
        {
            outputs.SetReal(j, 0, exact[j]);
        }

        for (int k = 0; k < widths.Count; k++)
        {
            int bits = widths[k];
            var (scale, zeroPoint) = Calibrate(weights, bits);
            t.Set("bits", bits);
            t.Set("scale", scale);
            t.Set("zero point", zeroPoint);
            int codes = table.AddRow(names[k] + " code");
            int values = table.AddRow(names[k] + " value");
            double[] restored = new double[n];
            double worst = 0.0;
            for (int i = 0; i < n; i++)
            {
                int code = Quantize(weights[i], scale, zeroPoint, bits);
                table.Set(codes, i, code);
                double value = Dequantize(code, scale, zeroPoint);
                table.SetReal(values, i, value);
                chart.Add(names[k], i + 1, Math.Abs(value - weights[i]));
                restored[i] = value;
                worst = Math.Max(worst, Math.Abs(value - weights[i]));
            }
            t.Set("memory (bits)", bits * n);
            t.Set("largest error", worst);
            // The same model with the restored weights: how far do its outputs move?
            for (int j = 0; j < inputs.Count; j++)
            {
                double y = Output(restored, inputs[j]);
                outputs.SetReal(j, k + 1, y);
                if ((y >= 0.0) != (exact[j] >= 0.0))
                {
                    outputs.Mark(j, k + 1, "pivot");
                }
            }
        }
    }
}

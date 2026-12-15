// Weight quantization: store each real weight as a small whole number (a code) with one shared scale and zero point, and see what the rounding costs.
package topics.languagemodels;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Quantization {
    private Quantization() {}

    private static final int FLOAT_BITS = 32; // the size of one weight before quantization

    /** The scale (the real distance between neighbouring codes) and the zero point (the code that stands for 0.0). */
    public record Calibration(double scale, int zeroPoint) {}

    /**
     * Choose the scale and the zero point for a set of weights.
     *
     * <p>The codes 0 to 2^bits - 1 are spread evenly from the smallest weight to the largest. The range
     * is stretched to include 0.0 first, so that zero keeps an exact code.
     */
    public static Calibration calibrate(double[] weights, int bits) {
        int levels = (1 << bits) - 1;
        double low = 0.0;
        double high = 0.0;
        for (double w : weights) {
            if (w < low) {
                low = w;
            }
            if (w > high) {
                high = w;
            }
        }
        double scale = (high - low) / levels;
        if (scale == 0.0) {
            scale = 1.0; // every weight is 0: any scale will do
        }
        int zeroPoint = (int) Math.floor(-low / scale + 0.5);
        return new Calibration(scale, zeroPoint);
    }

    /** The code nearest to the weight, kept inside the range of codes. */
    public static int quantize(double w, double scale, int zeroPoint, int bits) {
        int levels = (1 << bits) - 1;
        int code = (int) Math.floor(w / scale + 0.5) + zeroPoint;
        return Math.max(0, Math.min(levels, code));
    }

    /** The real number a code stands for. */
    public static double dequantize(int code, double scale, int zeroPoint) {
        return (code - zeroPoint) * scale;
    }

    /** A linear model with one output: the weighted sum of the inputs. */
    public static double output(double[] weights, double[] x) {
        double total = 0.0;
        for (int i = 0; i < weights.length; i++) {
            total += weights[i] * x[i];
        }
        return total;
    }

    public static void run(Json input, Tracer t) {
        t.legend("pivot", "Sign of the output flipped");
        TracedGrid table = t.grid("weights", input.get("weights"));
        int n = table.cols();
        double[] weights = new double[n];
        for (int i = 0; i < n; i++) {
            weights[i] = table.realValue(0, i);
        }
        List<double[]> inputs = new ArrayList<>();
        List<String> rows = new ArrayList<>();
        for (Json row : input.get("inputs").asList()) {
            double[] x = new double[row.size()];
            for (int i = 0; i < x.length; i++) {
                x[i] = row.get(i).asDouble();
            }
            inputs.add(x);
            rows.add("x" + inputs.size());
        }
        int[] widths = input.get("bits").asIntArray();
        List<String> names = new ArrayList<>();
        List<String> columns = new ArrayList<>(List.of("float"));
        for (int bits : widths) {
            names.add(bits + "-bit");
            columns.add(bits + "-bit");
        }
        TracedGrid outputs = t.table("outputs", rows, columns);
        TracedPlot chart = t.plot("rounding error", names, "weight", "absolute error");

        t.set("memory (bits)", FLOAT_BITS * n);
        double[] exact = new double[inputs.size()];
        for (int j = 0; j < inputs.size(); j++) {
            exact[j] = output(weights, inputs.get(j));
        }
        for (int j = 0; j < inputs.size(); j++) {
            outputs.setReal(j, 0, exact[j]);
        }

        for (int k = 0; k < widths.length; k++) {
            int bits = widths[k];
            Calibration fit = calibrate(weights, bits);
            double scale = fit.scale();
            int zeroPoint = fit.zeroPoint();
            t.set("bits", bits);
            t.set("scale", scale);
            t.set("zero point", zeroPoint);
            int codes = table.addRow(names.get(k) + " code");
            int values = table.addRow(names.get(k) + " value");
            double[] restored = new double[n];
            double worst = 0.0;
            for (int i = 0; i < n; i++) {
                int code = quantize(weights[i], scale, zeroPoint, bits);
                table.set(codes, i, code);
                double value = dequantize(code, scale, zeroPoint);
                table.setReal(values, i, value);
                chart.add(names.get(k), i + 1, Math.abs(value - weights[i]));
                restored[i] = value;
                worst = Math.max(worst, Math.abs(value - weights[i]));
            }
            t.set("memory (bits)", bits * n);
            t.set("largest error", worst);
            // The same model with the restored weights: how far do its outputs move?
            for (int j = 0; j < inputs.size(); j++) {
                double y = output(restored, inputs.get(j));
                outputs.setReal(j, k + 1, y);
                if ((y >= 0.0) != (exact[j] >= 0.0)) {
                    outputs.mark(j, k + 1, "pivot");
                }
            }
        }
    }
}

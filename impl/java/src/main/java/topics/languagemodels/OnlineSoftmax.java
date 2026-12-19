// Online softmax: the softmax of a row of attention scores, and the attention output it weights, computed
// in one pass over the scores, a tile at a time. A running maximum keeps every exponent at or below zero; a
// running sum and a running output are kept relative to that maximum and rescaled by exp(old - new) whenever
// it grows. The whole row of scores is never needed at once, which is what lets tiled attention kernels keep
// only one tile in fast memory. The result is checked against the ordinary two-pass computation.
package topics.languagemodels;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class OnlineSoftmax {
    private static final int MAX = 0, RESCALE = 1, SUM = 2, OUT1 = 3, OUT2 = 4; // the columns of the running table
    private static final List<String> COLUMNS = List.of("max m", "rescale", "sum l", "out 1", "out 2");
    private static final double LARGEST_EXPONENT = 709.0; // exp of anything larger is beyond the largest double, about 1.8e308

    private OnlineSoftmax() {}

    /** The number to two decimal places without trailing zeros, written the same way in every language. */
    public static String decimal(double value) {
        long hundredths = (long) (Math.abs(value) * 100.0 + 0.5);
        String text = Long.toString(hundredths / 100);
        if (hundredths % 100 != 0) {
            text += "." + (hundredths % 100 / 10);
            if (hundredths % 10 != 0) {
                text += hundredths % 10;
            }
        }
        return value < 0.0 && hundredths > 0 ? "-" + text : text;
    }

    /** How big a rescale factor is, for a note. */
    private static String sizeOf(double factor) {
        if (factor >= 0.01) {
            return " = " + decimal(factor);
        }
        if (factor == 0.0) {
            return ", which is 0 in a double: the earlier terms vanish";
        }
        return ", less than 0.01";
    }

    /** What one pass leaves: the final maximum m, the sum l of exp(score - m) and the output o; the attention output is o / l. */
    public record Pass(double m, double total, double[] out) {}

    /** One pass over the scores, tile at a time. */
    public static Pass onlinePass(TracedArray scores, TracedGrid values, int tile, TracedGrid running, Tracer t) {
        int n = scores.size();
        double m = 0.0;
        double total = 0.0;
        double[] out = {0.0, 0.0};
        int rescales = 0;
        for (int start = 0; start < n; start += tile) {
            int end = Math.min(start + tile, n) - 1;
            scores.range("tile", start, end);
            int row = running.addRow(end > start ? (start + 1) + "-" + (end + 1) : Integer.toString(start + 1));
            List<Integer> seen = new ArrayList<>(); // the tile is read once
            for (int i = start; i <= end; i++) {
                seen.add(scores.get(i));
            }
            int tileMax = seen.get(0);
            for (int s : seen) {
                tileMax = Math.max(tileMax, s);
            }
            if (start == 0) {
                m = tileMax;
                running.setText(row, RESCALE, "-");
            } else if (tileMax > m) {
                double factor = Fmath.exp(m - tileMax); // the old terms were relative to m, they must be relative to tileMax
                t.note("The maximum grows from " + decimal(m) + " to " + tileMax + ": everything summed so far is multiplied "
                        + "by exp(" + decimal(m) + " - " + tileMax + ")" + sizeOf(factor));
                m = tileMax;
                total *= factor;
                out[0] *= factor;
                out[1] *= factor;
                rescales++;
                running.setReal(row, RESCALE, factor);
                running.mark(row, RESCALE, "active");
            } else {
                running.setText(row, RESCALE, "-");
            }
            for (int k = 0; k < seen.size(); k++) {
                double weight = Fmath.exp(seen.get(k) - m); // never more than 1: the exponent is at most 0
                int v1 = values.get(start + k, 0);
                int v2 = values.get(start + k, 1);
                total += weight;
                out[0] += weight * v1;
                out[1] += weight * v2;
            }
            running.setReal(row, MAX, m);
            running.setReal(row, SUM, total);
            running.setReal(row, OUT1, out[0]);
            running.setReal(row, OUT2, out[1]);
        }
        scores.range("tile", 1, 0);
        t.set("rescales", rescales);
        return new Pass(m, total, out);
    }

    /**
     * The ordinary computation, for checking: find the maximum, then sum exp(score - maximum) and the
     * weighted values, then divide.
     */
    public static double[] twoPass(int[] scores, int[][] values) {
        int m = scores[0];
        for (int s : scores) {
            m = Math.max(m, s);
        }
        double total = 0.0;
        double[] out = {0.0, 0.0};
        for (int i = 0; i < scores.length; i++) {
            double weight = Fmath.exp(scores[i] - m);
            total += weight;
            out[0] += weight * values[i][0];
            out[1] += weight * values[i][1];
        }
        return new double[] {out[0] / total, out[1] / total};
    }

    /** The softmax itself, from the final m and l: this needs a second read of every score. */
    public static List<Double> probabilities(TracedArray scores, TracedGrid values, double m, double total, int column) {
        List<Double> result = new ArrayList<>();
        for (int i = 0; i < scores.size(); i++) {
            double p = Fmath.exp(scores.get(i) - m) / total;
            values.setReal(i, column, p);
            result.add(p);
        }
        return result;
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Rescaled");
        int[] rawScores = input.get("scores").asIntArray();
        List<Json> valueRows = input.get("values").asList();
        int[][] rawValues = new int[valueRows.size()][];
        for (int i = 0; i < rawValues.length; i++) {
            rawValues[i] = valueRows.get(i).asIntArray();
        }
        int tile = input.get("tile").asInt();
        int n = rawScores.length;
        List<String> labels = new ArrayList<>();
        for (int i = 0; i < n; i++) {
            labels.add("k" + (i + 1));
        }
        TracedArray scores = t.labelledArray("scores", rawScores, labels);
        TracedGrid values = t.table("values", labels, List.of("v1", "v2", "weight"));
        for (int i = 0; i < n; i++) {
            values.set(i, 0, rawValues[i][0]);
            values.set(i, 1, rawValues[i][1]);
        }
        TracedGrid running = t.table("running", List.of(), COLUMNS);
        t.set("tile size", tile);
        int largest = rawScores[0];
        for (int s : rawScores) {
            largest = Math.max(largest, s);
        }
        if (largest > LARGEST_EXPONENT) {
            int digits = (int) (largest / Fmath.log(10.0));
            t.note("A naive softmax would start with exp(" + largest + "), about 10^" + digits + ": beyond the largest double "
                    + "(about 1.8 x 10^308). It overflows to infinity and infinity / infinity is not a number. "
                    + "Subtracting the maximum first keeps every exponent at or below 0");
        }
        Pass pass = onlinePass(scores, values, tile, running, t);
        double[] result = {pass.out()[0] / pass.total(), pass.out()[1] / pass.total()};
        int row = running.addRow("o / l");
        running.setReal(row, OUT1, result[0]);
        running.setReal(row, OUT2, result[1]);
        running.mark(row, OUT1, "done");
        running.mark(row, OUT2, "done");
        double[] expected = twoPass(rawScores, rawValues);
        double gap = Math.max(Math.abs(result[0] - expected[0]), Math.abs(result[1] - expected[1]));
        String agreement = gap < 1e-12 ? "equal to 12 decimal places" : "different";
        t.note("Attention output (" + decimal(result[0]) + ", " + decimal(result[1]) + ") after one pass; the two-pass "
                + "computation gives (" + decimal(expected[0]) + ", " + decimal(expected[1]) + "): " + agreement + ". "
                + "The weights themselves need a second read of the scores");
        probabilities(scores, values, pass.m(), pass.total(), 2);
    }
}

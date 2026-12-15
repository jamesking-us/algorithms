// Sampling the next token: temperature reshapes the probabilities, top-k and top-p cut off the unlikely tail, and a random draw picks one.
package topics.languagemodels;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class TemperatureSampling {
    private TemperatureSampling() {}

    // The colours of the outlines drawn for the temperatures being compared.
    private static final String[] COLOURS = {"tree", "pivot", "target", "visited"};

    /** The number to two decimal places without trailing zeros, written the same way in every language. */
    public static String decimal(double value) {
        long hundredths = (long) Math.floor(Math.abs(value) * 100.0 + 0.5);
        String text = Long.toString(hundredths / 100);
        if (hundredths % 100 != 0) {
            text += "." + (hundredths % 100 / 10);
            if (hundredths % 10 != 0) {
                text += hundredths % 10;
            }
        }
        return value < 0.0 && hundredths > 0 ? "-" + text : text;
    }

    /** Probabilities in proportion to e^(score / temperature). At temperature 0 the top score takes everything. */
    public static double[] softmax(double[] scores, double temperature) {
        int top = 0;
        for (int i = 1; i < scores.length; i++) {
            if (scores[i] > scores[top]) {
                top = i;
            }
        }
        double[] raised = new double[scores.length];
        if (temperature <= 0.0) {
            raised[top] = 1.0;
            return raised;
        }
        // Subtracting the largest score first keeps exp from overflowing; the common factor cancels in the division.
        for (int i = 0; i < scores.length; i++) {
            raised[i] = Fmath.exp((scores[i] - scores[top]) / temperature);
        }
        return renormalise(raised);
    }

    /** The tokens that still have a chance, most likely first; equally likely ones in table order. */
    public static List<Integer> ranked(double[] p) {
        List<Integer> order = new ArrayList<>();
        for (int i = 0; i < p.length; i++) {
            if (p[i] > 0.0) {
                int at = order.size();
                while (at > 0 && p[order.get(at - 1)] < p[i]) {
                    at--;
                }
                order.add(at, i);
            }
        }
        return order;
    }

    /** Keep only the k most likely tokens. */
    public static double[] topK(double[] p, int k) {
        double[] kept = new double[p.length];
        List<Integer> order = ranked(p);
        for (int i : order.subList(0, Math.min(k, order.size()))) {
            kept[i] = p[i];
        }
        return renormalise(kept);
    }

    /** Keep the smallest set of most likely tokens whose probabilities add up to at least `mass` (the nucleus). */
    public static double[] topP(double[] p, double mass) {
        double[] kept = new double[p.length];
        double total = 0.0;
        for (int i : ranked(p)) {
            kept[i] = p[i];
            total += p[i];
            if (total >= mass) {
                break;
            }
        }
        return renormalise(kept);
    }

    /** Scale what is left so that it adds up to 1 again. */
    public static double[] renormalise(double[] p) {
        double total = 0.0;
        for (double value : p) {
            total += value;
        }
        double[] scaled = new double[p.length];
        for (int i = 0; i < p.length; i++) {
            scaled[i] = p[i] / total;
        }
        return scaled;
    }

    /** The token whose slice of the line from 0 to 1 holds `draw`: slices are laid end to end in table order. */
    public static int pick(double[] p, double draw) {
        int chosen = -1;
        double cumulative = 0.0;
        for (int i = 0; i < p.length; i++) {
            if (p[i] > 0.0) {
                cumulative += p[i];
                chosen = i;
                if (draw < cumulative) {
                    break;
                }
            }
        }
        return chosen;
    }

    /** The probabilities as the outline of a bar chart: bar i stands on the stretch from i to i + 1. */
    public static List<double[]> outline(double[] p) {
        List<double[]> line = new ArrayList<>();
        line.add(new double[] {0.0, 0.0});
        for (int i = 0; i < p.length; i++) {
            line.add(new double[] {i, p[i]});
            line.add(new double[] {i + 1, p[i]});
        }
        line.add(new double[] {p.length, 0.0});
        return line;
    }

    /** Add a row to the table for a distribution; a token that was cut off gets no number. */
    private static void show(TracedGrid table, String label, double[] p) {
        int row = table.addRow(label);
        for (int i = 0; i < p.length; i++) {
            if (p[i] > 0.0) {
                table.setReal(row, i, p[i]);
            }
        }
    }

    /** Mark the tokens that a cut-off removed. */
    private static void cut(TracedPlane plane, List<Integer> dots, double[] before, double[] after) {
        List<Integer> gone = new ArrayList<>();
        for (int i = 0; i < before.length; i++) {
            if (before[i] > 0.0 && after[i] == 0.0) {
                gone.add(dots.get(i));
            }
        }
        if (!gone.isEmpty()) {
            plane.markAll(gone, "rejected");
        }
    }

    public static void run(Json input, Tracer t) {
        TracedGrid table = t.grid("scores", input.get("scores"));
        List<String> tokens = new ArrayList<>();
        for (Json label : input.get("scores").get("col_labels").asList()) {
            tokens.add(label.asString());
        }
        int n = tokens.size();
        double[] scores = new double[n];
        for (int i = 0; i < n; i++) {
            scores[i] = table.realValue(0, i);
        }
        TracedPlane plane = t.plane("distribution", input.get("plane"));
        List<Integer> dots = new ArrayList<>();
        for (int i = 0; i < n; i++) {
            dots.add(plane.add(i + 0.5, 0.0, tokens.get(i), "dot"));
        }
        t.legend("path", "Sampled from");
        t.legend("rejected", "Cut off");

        // The same scores at several temperatures: low sharpens the distribution, high flattens it.
        List<Double> compared = new ArrayList<>();
        for (Json value : input.get("compare").asList()) {
            compared.add(value.asDouble());
        }
        for (int c = 0; c < compared.size(); c++) {
            String name = "T = " + decimal(compared.get(c));
            t.legend(COLOURS[c % COLOURS.length], name);
            double[] sharpened = softmax(scores, compared.get(c));
            show(table, name, sharpened);
            plane.path(name, outline(sharpened), false, COLOURS[c % COLOURS.length]);
        }

        // The distribution to draw from: the chosen temperature, then the cut-offs.
        double temperature = input.get("temperature").asDouble();
        t.set("temperature", temperature);
        double[] p = softmax(scores, temperature);
        if (!compared.contains(temperature)) {
            show(table, "T = " + decimal(temperature), p);
        }
        plane.path("sampled from", outline(p), false, "path");
        int k = input.get("top_k").asInt();
        if (0 < k && k < n) {
            t.set("top-k", k);
            double[] kept = topK(p, k);
            cut(plane, dots, p, kept);
            p = kept;
            show(table, "top-k " + k, p);
            plane.path("sampled from", outline(p), false, "path");
        }
        double mass = input.get("top_p").asDouble();
        if (mass < 1.0) {
            t.set("top-p", mass);
            double[] kept = topP(p, mass);
            cut(plane, dots, p, kept);
            p = kept;
            show(table, "top-p " + decimal(mass), p);
            plane.path("sampled from", outline(p), false, "path");
        }

        // The same prompt, sampled again and again.
        int draws = input.get("draws").asInt();
        if (draws == 0) {
            return;
        }
        Prng prng = new Prng(input.get("seed").asLong());
        List<String> numbers = new ArrayList<>();
        for (int d = 0; d < draws; d++) {
            numbers.add(String.valueOf(d + 1));
        }
        TracedGrid outputs = t.table("outputs", List.of("token"), numbers);
        int tally = table.addRow("times drawn");
        int[] counts = new int[n];
        for (int d = 0; d < draws; d++) {
            double draw = prng.nextDouble();
            t.set("draw", draw);
            int chosen = pick(p, draw);
            plane.probe(dots.get(chosen));
            counts[chosen] += 1;
            table.set(tally, chosen, counts[chosen]);
            outputs.setText(0, d, tokens.get(chosen));
        }
        int different = 0;
        for (int count : counts) {
            if (count > 0) {
                different++;
            }
        }
        t.note(draws + " draws from the same scores gave " + different + " different token" + (different == 1 ? "" : "s"));
    }
}

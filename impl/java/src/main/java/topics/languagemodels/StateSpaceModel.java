// A state-space layer: a fixed-size state updated once per token by a linear recurrence, h = a*h + b*u, where
// a says how much of the old state is kept and b how much of the token's input u is written. With a and b fixed,
// every channel forgets at its own steady rate whatever arrives. In the selective version a and b are computed
// from the token itself through gates, so a marked token can be written and then kept, and another token can wipe
// the state. The task is scripted: remember the value of the token marked with a star and give it at the "?".
// Causal attention over the same tokens is run for comparison: it finds the value too, but it keeps every token
// and reads all of them for every new one, while the state's work per token never grows.
//
// The channels, gate weights and attention scores are set by hand in the input: the recurrence and the gates
// are the real mechanism, at toy size.
package topics.languagemodels;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class StateSpaceModel {
    private static final int KEEP = 0, WRITE = 1, STATE = 2; // the columns of the state table

    private StateSpaceModel() {}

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

    /** A token: a digit, a starred digit to remember ("*7"), a wipe ("x") or the question ("?"). */
    static final class Token {
        final String text;
        final boolean star;
        final boolean wipe;
        final boolean query;
        final int value;

        Token(String text) {
            this.text = text;
            star = text.startsWith("*");
            wipe = text.equals("x");
            query = text.equals("?");
            value = star ? Integer.parseInt(text.substring(1)) : (wipe || query ? 0 : Integer.parseInt(text));
        }
    }

    /** A gate between 0 and 1: the sigmoid of a bias plus a weight for each feature the token has. */
    static double gate(double[] weights, Token token) {
        double total = weights[0];
        if (token.star) {
            total += weights[1];
        }
        if (token.wipe) {
            total += weights[2];
        }
        return Fmath.sigmoid(total);
    }

    /** What the question asks for: the value of the last starred token, or 0 if a wipe came after it. */
    static int recallTarget(List<Token> tokens) {
        int target = 0;
        for (Token token : tokens) {
            if (token.star) {
                target = token.value;
            }
            if (token.wipe) {
                target = 0;
            }
        }
        return target;
    }

    /**
     * Causal attention from position upto over every position up to it: the score of a starred token is
     * starScore, of any other 0; the answer is the softmax-weighted sum of the values.
     */
    static double attend(List<Token> tokens, int upto, double starScore) {
        double top = 0.0;
        for (int i = 0; i <= upto; i++) {
            if (tokens.get(i).star) {
                top = starScore;
            }
        }
        double total = 0.0;
        double mixed = 0.0;
        for (int i = 0; i <= upto; i++) {
            double weight = Fmath.exp((tokens.get(i).star ? starScore : 0.0) - top);
            total += weight;
            mixed += weight * tokens.get(i).value;
        }
        return mixed / total;
    }

    /**
     * Fixed channels, each h = a*h + b*u with constant a and b, and optionally one selective channel whose
     * a and b are gates computed from each token. The input u of every channel is the value of a starred token
     * and 0 for any other: the projection that a real layer would learn, set by hand here.
     */
    static final class StateSpace {
        private final double[] decays;
        private final boolean selective;
        private final double[] keep;
        private final double[] write;
        final List<String> names = new ArrayList<>();
        final TracedGrid table;
        final double[] h;
        private String keepMark = "idle"; // the marks the selective channel's gates show
        private String writeMark = "idle";

        StateSpace(Tracer t, double[] decays, boolean selective, double[] keep, double[] write) {
            this.decays = decays;
            this.selective = selective;
            this.keep = keep;
            this.write = write;
            for (double a : decays) {
                names.add("a=" + decimal(a));
            }
            if (selective) {
                names.add("selective");
            }
            table = t.table("state", names, List.of("keep a", "write b", "h"));
            h = new double[names.size()];
            for (int c = 0; c < decays.length; c++) {
                table.setReal(c, KEEP, decays[c]);
                table.setReal(c, WRITE, 1.0);
                table.setReal(c, STATE, 0.0);
            }
            if (selective) {
                table.setReal(decays.length, STATE, 0.0);
            }
        }

        /** Update every channel with one token. */
        void step(Token token) {
            double u = token.star ? token.value : 0.0;
            for (int c = 0; c < decays.length; c++) {
                h[c] = decays[c] * h[c] + u;
                table.setReal(c, STATE, h[c]);
            }
            if (selective) {
                int c = decays.length;
                double a = gate(keep, token);
                double b = gate(write, token);
                h[c] = a * h[c] + b * token.value;
                table.setReal(c, KEEP, a);
                table.setReal(c, WRITE, b);
                table.setReal(c, STATE, h[c]);
                String newKeepMark = a < 0.5 ? "rejected" : "idle"; // a closed keep gate forgets
                String newWriteMark = b > 0.5 ? "active" : "idle"; // an open write gate stores the token
                if (!newKeepMark.equals(keepMark)) {
                    table.mark(c, KEEP, newKeepMark);
                    keepMark = newKeepMark;
                }
                if (!newWriteMark.equals(writeMark)) {
                    table.mark(c, WRITE, newWriteMark);
                    writeMark = newWriteMark;
                }
            }
        }
    }

    private static double[] doublesOf(Json list) {
        double[] out = new double[list.size()];
        for (int i = 0; i < out.length; i++) {
            out[i] = list.get(i).asDouble();
        }
        return out;
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "Marked to remember");
        t.legend("rejected", "Wipe / forget");
        t.legend("active", "Write");
        List<Token> tokens = new ArrayList<>();
        for (String word : input.get("tokens").asString().trim().split("\\s+")) {
            if (!word.isEmpty()) {
                tokens.add(new Token(word));
            }
        }
        int n = tokens.size();
        int[] values = new int[n];
        List<String> labels = new ArrayList<>();
        for (int i = 0; i < n; i++) {
            values[i] = tokens.get(i).value;
            labels.add(tokens.get(i).text);
        }
        TracedArray strip = t.labelledArray("tokens", values, labels);
        for (int i = 0; i < n; i++) {
            if (tokens.get(i).star) {
                strip.mark(i, "target");
            }
            if (tokens.get(i).wipe) {
                strip.mark(i, "rejected");
            }
        }
        StateSpace model = new StateSpace(t, doublesOf(input.get("decays")), input.get("selective").asBoolean(),
                doublesOf(input.get("keep_gate")), doublesOf(input.get("write_gate")));
        List<String> names = model.names;
        TracedPlot memory = t.plot("memory", names, "token", "state h");
        TracedPlot cost = null;
        if (input.get("show_cost").asBoolean()) {
            cost = t.plot("work per token", List.of("state", "attention"), "token", "multiply-adds");
        }
        int stateWork = 2 * names.size(); // each channel: one multiply for a*h, one for b*u
        for (int i = 0; i < n; i++) {
            Token token = tokens.get(i);
            strip.pointer("t", i);
            if (token.query) {
                break;
            }
            model.step(token);
            for (int c = 0; c < names.size(); c++) {
                memory.add(names.get(c), i + 1, model.h[c]);
            }
            if (token.star || token.wipe) {
                memory.reference("to recall", token.value);
            }
            if (cost != null) {
                cost.add("state", i + 1, stateWork);
                cost.add("attention", i + 1, 2 * (i + 1)); // a score and a weighted value for every token so far
            }
        }
        int end = tokens.get(n - 1).query ? n - 1 : n;
        strip.pointer("t", -1);
        int expected = recallTarget(tokens);
        for (int c = 0; c < names.size(); c++) {
            double answer = model.h[c];
            boolean right = Math.abs(answer - expected) < 0.5;
            model.table.mark(c, STATE, right ? "done" : "rejected");
            t.note(names.get(c) + " answers " + decimal(answer) + ": " + (right ? "right" : "wrong")
                    + ", the value to recall is " + expected);
        }
        if (input.get("attention").asBoolean()) {
            double answer = attend(tokens, end - 1, input.get("star_score").asDouble());
            boolean right = Math.abs(answer - expected) < 0.5;
            t.note("Attention over all " + end + " tokens answers " + decimal(answer) + ": " + (right ? "right" : "wrong")
                    + ". It kept " + end + " keys and values; the state kept " + names.size() + " number(s)");
        }
    }
}

// Baum-Welch: learn the probabilities of a hidden Markov model from a sequence of observations alone.
//
// Each round is one step of expectation-maximisation. The forward table holds alpha[s][t], the probability of
// the first t + 1 observations ending in state s; the backward table holds beta[s][t], the probability of the
// rest given state s at step t. Their product, divided by the probability of the whole sequence, is how likely
// state s was at step t. Adding these up gives expected counts: how often each state started the sequence,
// moved to each state, and showed each symbol. Dividing the counts by their totals gives the new model. The
// probability of the observations can only go up from one round to the next.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class BaumWelch {
    private BaumWelch() {}

    /** start[s], transition[r][s] and emission[s][o], kept in one table: one row per state. */
    public record Model(TracedGrid table, int n, int m) {
        double start(int s) {
            return table.realValue(s, 0);
        }

        double transition(int r, int s) {
            return table.realValue(r, 1 + s);
        }

        double emission(int s, int o) {
            return table.realValue(s, 1 + n + o);
        }
    }

    /** alpha[s][t] = P(o_0 .. o_t, state s at t). Returns P(all observations). */
    public static double forward(Model model, TracedGrid alpha, int[] observations) {
        for (int s = 0; s < model.n(); s++) {
            alpha.setReal(s, 0, model.start(s) * model.emission(s, observations[0]));
        }
        for (int t = 1; t < observations.length; t++) {
            for (int s = 0; s < model.n(); s++) {
                double total = 0.0;
                for (int r = 0; r < model.n(); r++) {
                    total += alpha.realValue(r, t - 1) * model.transition(r, s);
                }
                alpha.setReal(s, t, total * model.emission(s, observations[t]));
            }
        }
        double likelihood = 0.0;
        for (int s = 0; s < model.n(); s++) {
            likelihood += alpha.realValue(s, observations.length - 1);
        }
        return likelihood;
    }

    /** beta[s][t] = P(o_t+1 .. o_T-1 | state s at t). */
    public static void backward(Model model, TracedGrid beta, int[] observations) {
        int last = observations.length - 1;
        for (int s = 0; s < model.n(); s++) {
            beta.setReal(s, last, 1.0);
        }
        for (int t = last - 1; t >= 0; t--) {
            for (int s = 0; s < model.n(); s++) {
                double total = 0.0;
                for (int r = 0; r < model.n(); r++) {
                    total += model.transition(s, r) * model.emission(r, observations[t + 1]) * beta.realValue(r, t + 1);
                }
                beta.setReal(s, t, total);
            }
        }
    }

    /** Fill the counts table, laid out like the model: expected starts, moves and emissions of each state. */
    public static void expectedCounts(Model model, TracedGrid alpha, TracedGrid beta, TracedGrid counts, int[] observations,
            double likelihood) {
        int n = model.n();
        for (int s = 0; s < n; s++) {
            counts.setReal(s, 0, alpha.realValue(s, 0) * beta.realValue(s, 0) / likelihood);
        }
        for (int r = 0; r < n; r++) {
            for (int s = 0; s < n; s++) {
                double total = 0.0; // expected number of moves r -> s: the sum over t of xi_t(r, s)
                for (int t = 0; t < observations.length - 1; t++) {
                    total += alpha.realValue(r, t) * model.transition(r, s) * model.emission(s, observations[t + 1])
                            * beta.realValue(s, t + 1);
                }
                counts.setReal(r, 1 + s, total / likelihood);
            }
        }
        for (int s = 0; s < n; s++) {
            for (int o = 0; o < model.m(); o++) {
                double total = 0.0; // expected number of times state s shows symbol o: the sum of gamma_t(s) where o_t = o
                for (int t = 0; t < observations.length; t++) {
                    if (observations[t] == o) {
                        total += alpha.realValue(s, t) * beta.realValue(s, t);
                    }
                }
                counts.setReal(s, 1 + n + o, total / likelihood);
            }
        }
    }

    /** Each part of each row of the model becomes the matching counts divided by their total. */
    public static void reEstimate(Model model, TracedGrid counts) {
        int n = model.n();
        double starts = 0.0;
        for (int s = 0; s < n; s++) {
            starts += counts.realValue(s, 0);
        }
        for (int s = 0; s < n; s++) {
            model.table().setReal(s, 0, counts.realValue(s, 0) / starts);
        }
        int[][] parts = {{1, 1 + n}, {1 + n, 1 + n + model.m()}};
        for (int[] part : parts) {
            for (int s = 0; s < n; s++) {
                double total = 0.0;
                for (int c = part[0]; c < part[1]; c++) {
                    total += counts.realValue(s, c);
                }
                if (total == 0.0) {
                    continue; // the state is never visited: keep its old probabilities
                }
                for (int c = part[0]; c < part[1]; c++) {
                    model.table().setReal(s, c, counts.realValue(s, c) / total);
                }
            }
        }
    }

    /** Run the rounds; show the first {@code shown} in full and only the log-likelihood of the others. */
    public static double train(Model model, TracedGrid alpha, TracedGrid beta, TracedGrid counts, TracedPlot chart, Tracer t,
            int[] observations, int rounds, int shown) {
        double logLikelihood;
        for (int round = 1; round <= rounds; round++) {
            if (round > shown) {
                t.pause();
            }
            double likelihood = forward(model, alpha, observations);
            logLikelihood = Fmath.log(likelihood);
            t.resume();
            chart.add("log-likelihood", round - 1, logLikelihood);
            t.set("log-likelihood", logLikelihood);
            if (round > shown) {
                t.pause();
            }
            backward(model, beta, observations);
            expectedCounts(model, alpha, beta, counts, observations, likelihood);
            reEstimate(model, counts);
            t.resume();
            t.set("round", round);
            if (round == shown && rounds > shown) {
                t.note("Skipping ahead: from here on only the log-likelihood is shown");
            }
        }
        for (int r = 0; r < model.n(); r++) { // the model as it ends up, after the rounds that were not shown
            for (int c = 0; c < model.table().cols(); c++) {
                model.table().setReal(r, c, model.table().realValue(r, c));
            }
        }
        logLikelihood = Fmath.log(forward(model, alpha, observations));
        chart.add("log-likelihood", rounds, logLikelihood);
        t.set("log-likelihood", logLikelihood);
        return logLikelihood;
    }

    private static String quoted(List<String> names) {
        List<String> out = new ArrayList<>();
        for (String name : names) {
            out.add("\"" + name + "\"");
        }
        return "[" + String.join(", ", out) + "]";
    }

    public static void run(Json input, Tracer t) {
        List<String> states = new ArrayList<>();
        for (Json s : input.get("states").asList()) {
            states.add(s.asString());
        }
        List<String> symbols = new ArrayList<>();
        for (Json s : input.get("symbols").asList()) {
            symbols.add(s.asString());
        }
        int[] observations = input.get("observations").asIntArray();
        int n = states.size();
        List<String> rows = new ArrayList<>();
        List<String> columns = new ArrayList<>(List.of("start"));
        for (int s = 0; s < n; s++) {
            rows.add(states.get(s));
            columns.add("to " + states.get(s).charAt(0));
        }
        for (String symbol : symbols) {
            columns.add("shows " + symbol);
        }
        List<String> values = new ArrayList<>();
        for (int s = 0; s < n; s++) {
            List<String> row = new ArrayList<>(List.of(Double.toString(input.get("start").get(s).asDouble())));
            for (Json p : input.get("transition").get(s).asList()) {
                row.add(Double.toString(p.asDouble()));
            }
            for (Json p : input.get("emission").get(s).asList()) {
                row.add(Double.toString(p.asDouble()));
            }
            values.add("[" + String.join(", ", row) + "]");
        }
        List<String> seen = new ArrayList<>();
        List<String> steps = new ArrayList<>();
        for (int o : observations) {
            seen.add(symbols.get(o));
            steps.add(symbols.get(o).substring(0, 1));
        }
        t.set("observations", String.join(" ", seen));
        TracedGrid table = t.grid("model", Json.parse("{\"values\": [" + String.join(", ", values) + "], \"row_labels\": "
                + quoted(rows) + ", \"col_labels\": " + quoted(columns) + "}"));
        TracedGrid alpha = t.table("forward", rows, steps);
        TracedGrid beta = t.table("backward", rows, steps);
        TracedGrid counts = t.table("expected counts", rows, columns);
        TracedPlot chart = t.plot("training", List.of("log-likelihood"), "round", "log P(observations)");
        train(new Model(table, n, symbols.size()), alpha, beta, counts, chart, t, observations, input.get("rounds").asInt(),
                input.get("shown").asInt());
    }
}

// Learning from preferences. A labeller is shown two answers at a time and says which is better. A reward
// model gives every answer a score r and is fitted by gradient ascent on the Bradley-Terry likelihood, in which
// answer w beats answer l with probability sigmoid(r_w - r_l). Direct preference optimisation (DPO) skips the
// reward model: it moves a policy, here a softmax over the same answers, so that the preferred answer of each
// pair gains probability relative to a frozen reference policy; beta sets how far from the reference it may go.
//
// The labeller is scripted: each answer has a hidden quality, and a comparison prefers the answer whose quality
// (plus, for a biased labeller, a bonus per word of length) is higher after Gaussian noise from the shared
// generator. The fitting and the DPO updates are the real computations, on five answers.
package topics.languagemodels;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class PreferenceLearning {
    private static final int QUALITY = 0, LENGTH = 1, REWARD = 2, REFERENCE = 3; // then one policy column per beta

    private PreferenceLearning() {}

    /** A preference: the answer the labeller chose and the other one. */
    record Pair(int winner, int loser) {}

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

    /** Probabilities proportional to exp(logit). The largest is subtracted first so exp cannot overflow. */
    static double[] softmax(double[] logits) {
        double top = logits[0];
        for (double value : logits) {
            if (value > top) {
                top = value;
            }
        }
        double[] weights = new double[logits.length];
        for (int k = 0; k < logits.length; k++) {
            weights[k] = Fmath.exp(logits[k] - top);
        }
        double total = 0.0;
        for (double weight : weights) {
            total += weight;
        }
        for (int k = 0; k < weights.length; k++) {
            weights[k] = weights[k] / total;
        }
        return weights;
    }

    /** The answers from the highest score to the lowest; equal scores keep their order. */
    static List<Integer> orderBy(double[] scores) {
        List<Integer> order = new ArrayList<>();
        for (int i = 0; i < scores.length; i++) {
            int k = order.size();
            while (k > 0 && scores[order.get(k - 1)] < scores[i]) {
                k--;
            }
            order.add(k, i);
        }
        return order;
    }

    /** The scripted labeller: pick two different answers and return (preferred, other). */
    static Pair label(Prng prng, double[] quality, int[] length, double noise, double lengthBias) {
        int n = quality.length;
        int i = prng.nextInt(n);
        int j = prng.nextInt(n - 1);
        if (j >= i) {
            j++;
        }
        double gap = (quality[i] + lengthBias * length[i]) - (quality[j] + lengthBias * length[j]);
        gap += noise * prng.nextGaussian();
        return gap > 0.0 ? new Pair(i, j) : new Pair(j, i);
    }

    /** Gradient ascent on the mean log-likelihood of the preferences under the Bradley-Terry model. */
    static double[] fitRewards(List<Pair> pairs, int n, int epochs, double rate, TracedPlot chart, List<String> names, int every) {
        double[] reward = new double[n];
        for (int epoch = 1; epoch <= epochs; epoch++) {
            double[] gradient = new double[n];
            for (Pair pair : pairs) {
                double push = 1.0 - Fmath.sigmoid(reward[pair.winner()] - reward[pair.loser()]); // how surprised the model still is
                gradient[pair.winner()] += push;
                gradient[pair.loser()] -= push;
            }
            for (int k = 0; k < n; k++) {
                reward[k] += rate * gradient[k] / pairs.size();
            }
            if (epoch % every == 0 || epoch == 1) {
                for (int k = 0; k < n; k++) {
                    chart.add(names.get(k), epoch, reward[k]);
                }
            }
        }
        return reward;
    }

    /**
     * DPO on a softmax policy over the answers, starting from the reference. For a pair (w, l) the margin is
     * beta times how much more the policy favours w over l than the reference does; the loss is -log sigmoid(margin).
     * The table shows the policy after epochs 1, 2, 4, 8 and so on: a small beta needs many more epochs.
     */
    static double[] trainDpo(List<Pair> pairs, double[] reference, double beta, int epochs, double rate, TracedGrid table, int column) {
        int n = reference.length;
        double[] logits = reference.clone();
        int shown = 1; // the next epoch after which the table is brought up to date
        for (int epoch = 1; epoch <= epochs; epoch++) {
            double[] gradient = new double[n];
            for (Pair pair : pairs) {
                int w = pair.winner();
                int l = pair.loser();
                double margin = beta * ((logits[w] - logits[l]) - (reference[w] - reference[l]));
                double push = beta * (1.0 - Fmath.sigmoid(margin));
                gradient[w] += push;
                gradient[l] -= push;
            }
            for (int k = 0; k < n; k++) {
                logits[k] += rate * gradient[k] / pairs.size();
            }
            if (epoch == shown || epoch == epochs) {
                double[] policy = softmax(logits);
                for (int k = 0; k < n; k++) {
                    table.setReal(k, column, policy[k]);
                }
                shown *= 2;
            }
        }
        return softmax(logits);
    }

    /** A probability as a whole number of percent, rounded to the nearest. */
    static int percent(double p) {
        return (int) (p * 100.0 + 0.5);
    }

    private static String ranking(List<Integer> order, List<String> names) {
        List<String> parts = new ArrayList<>();
        for (int k : order) {
            parts.add(names.get(k));
        }
        return String.join(" > ", parts);
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Ranked as truly");
        t.legend("rejected", "Ranked out of place");
        List<Json> answers = input.get("answers").asList();
        int n = answers.size();
        List<String> names = new ArrayList<>();
        List<String> rows = new ArrayList<>();
        double[] quality = new double[n];
        int[] length = new int[n];
        for (int k = 0; k < n; k++) {
            Json a = answers.get(k);
            names.add(a.get("name").asString());
            rows.add(a.get("name").asString() + ": " + a.get("text").asString());
            quality[k] = a.get("quality").asDouble();
            length[k] = a.get("length").asInt();
        }
        List<Json> betaList = input.get("betas").asList();
        double[] betas = new double[betaList.size()];
        for (int b = 0; b < betas.length; b++) {
            betas[b] = betaList.get(b).asDouble();
        }
        Prng prng = new Prng(input.get("seed").asLong());
        TracedGrid wins = t.table("wins", names, names);
        List<String> columns = new ArrayList<>(List.of("quality", "length", "reward", "reference"));
        for (double b : betas) {
            columns.add("policy beta=" + decimal(b));
        }
        TracedGrid table = t.table("answers", rows, columns);
        List<Json> referenceList = input.get("reference").asList();
        double[] reference = new double[referenceList.size()];
        for (int k = 0; k < reference.length; k++) {
            reference[k] = referenceList.get(k).asDouble();
        }
        double[] start = softmax(reference);
        for (int k = 0; k < n; k++) {
            table.setReal(k, QUALITY, quality[k]);
            table.set(k, LENGTH, length[k]);
            table.setReal(k, REFERENCE, start[k]);
        }
        int[][] counts = new int[n][n];
        List<Pair> pairs = new ArrayList<>();
        int comparisons = input.get("comparisons").asInt();
        for (int c = 0; c < comparisons; c++) {
            Pair pair = label(prng, quality, length, input.get("noise").asDouble(), input.get("length_bias").asDouble());
            pairs.add(pair);
            counts[pair.winner()][pair.loser()]++;
            wins.set(pair.winner(), pair.loser(), counts[pair.winner()][pair.loser()]);
        }
        TracedPlot chart = t.plot("reward model", names, "epoch", "reward");
        int every = input.get("show_every").asInt();
        double[] reward = fitRewards(pairs, n, input.get("epochs").asInt(), input.get("rate").asDouble(), chart, names, every);
        List<Integer> learned = orderBy(reward);
        List<Integer> truth = orderBy(quality);
        for (int place = 0; place < n; place++) {
            int k = learned.get(place);
            table.setReal(k, REWARD, reward[k]);
            table.mark(k, REWARD, k == truth.get(place) ? "done" : "rejected");
        }
        String verdict = learned.equals(truth) ? "the same order" : "a different order";
        t.note("Rewards rank the answers " + ranking(learned, names) + "; their hidden quality ranks them "
                + ranking(truth, names) + ": " + verdict);
        for (int b = 0; b < betas.length; b++) {
            double beta = betas[b];
            double[] policy = trainDpo(pairs, reference, beta, input.get("dpo_epochs").asInt(), input.get("dpo_rate").asDouble(),
                    table, REFERENCE + 1 + b);
            // The policy DPO aims at, if the reward model is right: the reference reweighted by exp(reward / beta).
            double[] shifted = new double[n];
            for (int k = 0; k < n; k++) {
                shifted[k] = reference[k] + reward[k] / beta;
            }
            double[] target = softmax(shifted);
            int top = orderBy(policy).get(0);
            t.note("DPO with beta = " + decimal(beta) + ": the policy gives " + names.get(top) + " " + percent(policy[top])
                    + "% (the reference gave " + percent(start[top]) + "%). Reweighting the reference by exp(reward / beta) "
                    + "predicts " + percent(target[top]) + "%");
        }
    }
}

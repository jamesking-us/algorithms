// PPO's clipped objective on a three-armed bandit. A policy (a softmax over one preference per arm) collects a
// batch of pulls; each pull's advantage is its reward minus the batch's average. Then several epochs of gradient
// ascent reuse that one batch. Every step weighs a pull by the probability ratio new policy / old policy, which
// starts at 1 and drifts as the policy changes. Without clipping nothing stops the drift: a lucky batch can push
// the policy onto one arm so hard that it never tries the others again. The clipped objective takes the smaller
// of ratio * advantage and clip(ratio, 1 - epsilon, 1 + epsilon) * advantage, so once a pull's ratio has left
// the band in the direction its advantage favours, that pull stops pushing.
//
// The bandit's rewards are scripted (a mean per arm plus Gaussian noise from the shared generator); the policy,
// the ratios and the updates are the real computation.
package topics.gamesearch;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.PlotOptions;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class PpoClipping {
    private static final int MEAN = 0, TAKEN = 1, ADVANTAGE = 2, OLD = 3, NEW = 4, RATIO = 5; // the batch table's columns

    private PpoClipping() {}

    /** Probabilities proportional to exp(preference). The largest is subtracted first so exp cannot overflow. */
    static double[] softmax(double[] preferences) {
        double top = preferences[0];
        for (double value : preferences) {
            if (value > top) {
                top = value;
            }
        }
        double[] weights = new double[preferences.length];
        double total = 0.0;
        for (int k = 0; k < preferences.length; k++) {
            weights[k] = Fmath.exp(preferences[k] - top);
        }
        for (double weight : weights) {
            total += weight;
        }
        for (int k = 0; k < weights.length; k++) {
            weights[k] /= total;
        }
        return weights;
    }

    /** The arm whose slice of [0, 1) contains u, the slices being as wide as the probabilities. */
    static int sample(double[] probabilities, double u) {
        double edge = 0.0;
        for (int arm = 0; arm < probabilities.length - 1; arm++) {
            edge += probabilities[arm];
            if (u < edge) {
                return arm;
            }
        }
        return probabilities.length - 1;
    }

    /** The number to two decimal places without trailing zeros, written the same way in every language. */
    static String decimal(double value) {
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

    /** The average reward the policy would earn: known here because the bandit is scripted. */
    static double expectedReturn(double[] policy, double[] means) {
        double total = 0.0;
        for (int arm = 0; arm < policy.length; arm++) {
            total += policy[arm] * means[arm];
        }
        return total;
    }

    /** One batch of pulls: the arms and their advantages. */
    record Batch(List<Integer> arms, List<Double> advantages) {}

    /** One training run. A null epsilon means the plain, unclipped surrogate objective. */
    static final class Learner {
        private final double[] means;
        private final double noise;
        private final Double epsilon;
        private final double rate;
        private final Prng prng;
        final double[] preference;

        Learner(double[] means, double noise, Double epsilon, double rate, Prng prng) {
            this.means = means;
            this.noise = noise;
            this.epsilon = epsilon;
            this.rate = rate;
            this.prng = prng;
            this.preference = new double[means.length];
        }

        /** Pull {@code size} arms from the current policy. */
        Batch collect(int size) {
            double[] policy = softmax(preference);
            List<Integer> arms = new ArrayList<>();
            List<Double> rewards = new ArrayList<>();
            for (int i = 0; i < size; i++) {
                int arm = sample(policy, prng.nextDouble());
                arms.add(arm);
                rewards.add(means[arm] + noise * prng.nextGaussian());
            }
            double average = 0.0;
            for (double reward : rewards) {
                average += reward;
            }
            average /= size;
            List<Double> advantages = new ArrayList<>();
            for (double reward : rewards) {
                advantages.add(reward - average);
            }
            return new Batch(arms, advantages);
        }

        /** One step of gradient ascent on the surrogate objective over the whole batch. */
        void epoch(Batch batch, double[] old) {
            double[] policy = softmax(preference);
            double[] gradient = new double[policy.length];
            for (int i = 0; i < batch.arms().size(); i++) {
                int arm = batch.arms().get(i);
                double advantage = batch.advantages().get(i);
                double ratio = policy[arm] / old[arm];
                if (epsilon != null) {
                    if (advantage > 0.0 && ratio > 1.0 + epsilon) {
                        continue; // clipped: this pull has pushed its arm up enough
                    }
                    if (advantage < 0.0 && ratio < 1.0 - epsilon) {
                        continue; // clipped: this pull has pushed its arm down enough
                    }
                }
                // d(ratio)/d preference(k) = ratio * (1 if k is the arm pulled, else 0, minus policy[k])
                for (int k = 0; k < policy.length; k++) {
                    gradient[k] += advantage * ratio * ((k == arm ? 1.0 : 0.0) - policy[k]);
                }
            }
            for (int k = 0; k < policy.length; k++) {
                preference[k] += rate * gradient[k] / batch.arms().size();
            }
        }
    }

    /** The arm the policy pulls most often; the first of them if several tie. */
    static int mostLikely(double[] policy) {
        int top = 0;
        for (int arm = 0; arm < policy.length; arm++) {
            if (policy[arm] > policy[top]) {
                top = arm;
            }
        }
        return top;
    }

    private static Double epsilonOf(Json run) {
        return run.get("epsilon").isNull() ? null : run.get("epsilon").asDouble();
    }

    /** A whole training run, untraced. Returns the final policy. */
    static double[] train(double[] means, double noise, Double epsilon, double rate, long seed, int iterations,
            int batchSize, int epochs) {
        Learner learner = new Learner(means, noise, epsilon, rate, new Prng(seed));
        for (int i = 0; i < iterations; i++) {
            double[] old = softmax(learner.preference);
            Batch batch = learner.collect(batchSize);
            for (int e = 0; e < epochs; e++) {
                learner.epoch(batch, old);
            }
        }
        return softmax(learner.preference);
    }

    public static void run(Json input, Tracer t) {
        t.legend("rejected", "Outside the clip band");
        List<Json> armsInput = input.get("arms").asList();
        List<String> names = new ArrayList<>();
        double[] means = new double[armsInput.size()];
        for (int arm = 0; arm < armsInput.size(); arm++) {
            names.add(armsInput.get(arm).get("name").asString());
            means[arm] = armsInput.get(arm).get("mean").asDouble();
        }
        List<Json> runs = input.get("runs").asList();
        List<String> runNames = new ArrayList<>();
        for (Json r : runs) {
            runNames.add(r.get("name").asString());
        }
        int iterations = input.get("iterations").asInt();
        int batchSize = input.get("batch").asInt();
        int epochs = input.get("epochs").asInt();
        double noise = input.get("noise").asDouble();
        double rate = input.get("rate").asDouble();
        long seed = input.get("seed").asLong();
        int best = 0;
        for (int arm = 0; arm < means.length; arm++) {
            if (means[arm] > means[best]) {
                best = arm;
            }
        }
        TracedPlot returns = t.plot("return", runNames, "iteration", "expected reward");
        returns.reference("best arm", means[best]);
        Double epsilon = epsilonOf(runs.get(0)); // the first run is shown in detail
        TracedPlot ratios = t.plot("ratio", names, "iteration", "new / old probability", new PlotOptions().logY());
        if (epsilon != null) {
            ratios.reference("1 + epsilon", 1.0 + epsilon);
            if (epsilon < 1.0) { // a ratio cannot fall below 0, so a wider band has no lower edge
                ratios.reference("1 - epsilon", 1.0 - epsilon);
            }
        }
        TracedGrid table = t.table("batch", names, List.of("mean", "pulls", "advantage", "old", "new", "ratio"));
        for (int arm = 0; arm < means.length; arm++) {
            table.setReal(arm, MEAN, means[arm]);
        }
        List<Learner> learners = new ArrayList<>();
        for (Json r : runs) {
            learners.add(new Learner(means, noise, epsilonOf(r), rate, new Prng(seed)));
        }
        for (int r = 0; r < runs.size(); r++) {
            returns.add(runNames.get(r), 0, expectedReturn(softmax(learners.get(r).preference), means));
        }
        for (int iteration = 1; iteration <= iterations; iteration++) {
            t.set("iteration", iteration);
            for (int r = 0; r < runs.size(); r++) {
                Learner learner = learners.get(r);
                double[] old = softmax(learner.preference);
                Batch batch = learner.collect(batchSize);
                for (int e = 0; e < epochs; e++) {
                    learner.epoch(batch, old);
                }
                double[] policy = softmax(learner.preference);
                if (r == 0) {
                    for (int arm = 0; arm < names.size(); arm++) {
                        int pulls = 0;
                        double total = 0.0;
                        for (int i = 0; i < batch.arms().size(); i++) {
                            if (batch.arms().get(i) == arm) {
                                pulls++;
                                total += batch.advantages().get(i);
                            }
                        }
                        double ratio = policy[arm] / old[arm];
                        table.set(arm, TAKEN, pulls);
                        if (pulls > 0) {
                            table.setReal(arm, ADVANTAGE, total / pulls);
                        } else {
                            table.setText(arm, ADVANTAGE, "-");
                        }
                        table.setReal(arm, OLD, old[arm]);
                        table.setReal(arm, NEW, policy[arm]);
                        table.setReal(arm, RATIO, ratio);
                        boolean outside = epsilon != null && (ratio > 1.0 + epsilon || ratio < 1.0 - epsilon);
                        table.mark(arm, RATIO, outside ? "rejected" : "idle");
                        ratios.add(names.get(arm), iteration, ratio);
                    }
                }
                returns.add(runNames.get(r), iteration, expectedReturn(policy, means));
            }
        }
        for (int r = 0; r < runs.size(); r++) {
            double[] policy = softmax(learners.get(r).preference);
            int top = mostLikely(policy);
            t.note(runNames.get(r) + ": expected reward " + decimal(expectedReturn(policy, means)) + " of a possible "
                    + decimal(means[best]) + "; the policy pulls " + names.get(top) + " "
                    + (int) (policy[top] * 100.0 + 0.5) + "% of the time");
        }
        int trials = input.get("trials").asInt();
        List<String> summary = new ArrayList<>();
        for (int r = 0; r < runs.size(); r++) {
            int locked = 0;
            double earned = 0.0;
            for (int trial = 1; trial <= trials; trial++) {
                double[] policy = train(means, noise, epsilonOf(runs.get(r)), rate, trial, iterations, batchSize, epochs);
                int top = mostLikely(policy);
                if (top != best && policy[top] >= 0.9) {
                    locked++;
                }
                earned += expectedReturn(policy, means);
            }
            summary.add(runNames.get(r) + " ends locked onto a worse arm in " + locked + " and earns "
                    + decimal(earned / trials) + " on average");
        }
        t.note("Trained again with seeds 1 to " + trials + ": " + String.join("; ", summary));
    }
}

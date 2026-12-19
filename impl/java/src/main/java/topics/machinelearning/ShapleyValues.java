// Shapley values: sharing out one prediction among the features that produced it.
//
// The features are added to a baseline one at a time, in some order, and each is credited with the amount the
// model's output moves when it joins. That amount depends on the order, so it is averaged over every ordering
// (or, as an estimate, over a few orderings drawn at random). A feature that has not joined yet is "absent":
// the model is given its baseline value instead of its real one.
package topics.machinelearning;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class ShapleyValues {
    private ShapleyValues() {}

    /** Two contributions closer than this are treated as equal. */
    static final double SAME = 1e-9;

    /** A sum of products: output = bias + Σ weight·(the product of the inputs the term names). */
    static final class Model {
        private final double bias;
        private final double[] weights;
        private final int[][] members;

        Model(Json spec) {
            bias = spec.get("bias").asDouble();
            List<Json> terms = spec.get("terms").asList();
            weights = new double[terms.size()];
            members = new int[terms.size()][];
            for (int k = 0; k < terms.size(); k++) {
                weights[k] = terms.get(k).get("weight").asDouble();
                members[k] = terms.get(k).get("of").asIntArray();
            }
        }

        double output(double[] x) {
            double total = bias;
            for (int k = 0; k < weights.length; k++) {
                double product = weights[k];
                for (int i : members[k]) {
                    product *= x[i];
                }
                total += product;
            }
            return total;
        }
    }

    private static boolean holds(int coalition, int feature) {
        return ((coalition >> feature) & 1) == 1;
    }

    /**
     * The model's output with the coalition's features at their real values and the rest at the baseline.
     *
     * <p>A coalition is a set of features, held as a bit mask: bit i is set when feature i has joined.
     */
    static double coalitionOutput(Model model, double[] point, double[] baseline, int coalition) {
        double[] mixed = new double[point.length];
        for (int i = 0; i < point.length; i++) {
            mixed[i] = holds(coalition, i) ? point[i] : baseline[i];
        }
        return model.output(mixed);
    }

    static String coalitionName(List<String> names, int coalition) {
        List<String> present = new ArrayList<>();
        for (int i = 0; i < names.size(); i++) {
            if (holds(coalition, i)) {
                present.add(names.get(i));
            }
        }
        return present.isEmpty() ? "none" : String.join("+", present);
    }

    static String orderingName(List<String> names, List<Integer> order) {
        List<String> parts = new ArrayList<>();
        for (int i : order) {
            parts.add(names.get(i));
        }
        return String.join(", ", parts);
    }

    private static List<Integer> firstOrdering(int count) {
        List<Integer> order = new ArrayList<>();
        for (int i = 0; i < count; i++) {
            order.add(i);
        }
        return order;
    }

    /** Rearranges `order` into the next ordering in dictionary order; false if it was the last one. */
    static boolean nextOrdering(List<Integer> order) {
        int i = order.size() - 2;
        while (i >= 0 && order.get(i) > order.get(i + 1)) {
            i--;
        }
        if (i < 0) {
            return false;
        }
        int j = order.size() - 1;
        while (order.get(j) < order.get(i)) {
            j--;
        }
        Collections.swap(order, i, j);
        int lo = i + 1;
        int hi = order.size() - 1;
        while (lo < hi) {
            Collections.swap(order, lo, hi);
            lo++;
            hi--;
        }
        return true;
    }

    /** What each feature adds when the features join in this order, indexed by feature. */
    static double[] contributions(double[] outputs, List<Integer> order) {
        double[] gains = new double[order.size()];
        int coalition = 0;
        for (int feature : order) {
            int joined = coalition | (1 << feature);
            gains[feature] = outputs[joined] - outputs[coalition];
            coalition = joined;
        }
        return gains;
    }

    /** The Shapley values: each feature's contribution averaged over every ordering. */
    static double[] exactValues(double[] outputs, int count) {
        double[] totals = new double[count];
        List<Integer> order = firstOrdering(count);
        int orderings = 0;
        do {
            double[] gains = contributions(outputs, order);
            for (int i = 0; i < count; i++) {
                totals[i] += gains[i];
            }
            orderings++;
        } while (nextOrdering(order));
        for (int i = 0; i < count; i++) {
            totals[i] /= orderings;
        }
        return totals;
    }

    /** Whether a and b always add the same amount to any coalition that holds neither of them. */
    static boolean interchangeable(double[] outputs, int count, int a, int b) {
        for (int coalition = 0; coalition < (1 << count); coalition++) {
            if (holds(coalition, a) || holds(coalition, b)) {
                continue;
            }
            if (Math.abs(outputs[coalition | (1 << a)] - outputs[coalition | (1 << b)]) > SAME) {
                return false;
            }
        }
        return true;
    }

    /** The traced part: orderings are walked one at a time and the running averages kept. */
    private static final class Walk {
        private final Tracer t;
        private final List<String> names;
        private final double[] outputs;
        private final TracedGrid coalitions;
        private final TracedGrid orderings;
        private final TracedPlot chart;
        private final double[] totals;
        private double[] first = new double[0];
        int seen = 0;
        boolean orderMatters = false;

        Walk(Tracer t, List<String> names, double[] outputs, TracedGrid coalitions) {
            this.t = t;
            this.names = names;
            this.outputs = outputs;
            this.coalitions = coalitions;
            orderings = t.table("orderings", List.of(), names);
            chart = t.plot("running average", names, "orderings so far", "average contribution");
            totals = new double[names.size()];
        }

        /** Adds the features in this order, crediting each with the change in output as it joins. */
        void take(List<Integer> order) {
            int row = orderings.addRow(orderingName(names, order));
            double[] gains = contributions(outputs, order);
            int coalition = 0;
            for (int feature : order) {
                coalition |= 1 << feature;
                coalitions.mark(coalition, 0, "active");
                orderings.setReal(row, feature, gains[feature]);
            }
            coalition = 0;
            for (int feature : order) {
                coalition |= 1 << feature;
                coalitions.mark(coalition, 0, "idle");
            }
            if (seen == 0) {
                first = gains;
            }
            seen++;
            for (int i = 0; i < names.size(); i++) {
                if (Math.abs(gains[i] - first[i]) > SAME) {
                    orderMatters = true;
                }
                totals[i] += gains[i];
                chart.add(names.get(i), seen, totals[i] / seen);
            }
            t.set("orderings", seen);
        }

        double[] averages() {
            double[] values = new double[totals.length];
            for (int i = 0; i < totals.length; i++) {
                values[i] = totals[i] / seen;
            }
            return values;
        }
    }

    private static double[] numbers(Json list) {
        double[] values = new double[list.size()];
        for (int i = 0; i < values.length; i++) {
            values[i] = list.get(i).asDouble();
        }
        return values;
    }

    public static void run(Json input, Tracer t) {
        List<String> names = new ArrayList<>();
        for (Json name : input.get("features").asList()) {
            names.add(name.asString());
        }
        int count = names.size();
        double[] point = numbers(input.get("point"));
        double[] baseline = numbers(input.get("baseline"));
        Model model = new Model(input.get("model"));
        int samples = input.get("samples").asInt();
        t.legend("active", "Coalitions this ordering passes through");
        t.legend("done", "Interchangeable features");
        t.legend("target", "Furthest from the exact value");

        List<String> columns = samples > 0
                ? List.of("value here", "baseline", "estimate", "exact")
                : List.of("value here", "baseline", "Shapley value");
        TracedGrid features = t.table("features", names, columns);
        for (int i = 0; i < count; i++) {
            features.setReal(i, 0, point[i]);
            features.setReal(i, 1, baseline[i]);
        }

        // The model is run once for every coalition: members at their real values, the rest at the baseline.
        List<String> coalitionNames = new ArrayList<>();
        for (int coalition = 0; coalition < (1 << count); coalition++) {
            coalitionNames.add(coalitionName(names, coalition));
        }
        TracedGrid coalitions = t.table("coalitions", coalitionNames, List.of("model output"));
        double[] outputs = new double[1 << count];
        for (int coalition = 0; coalition < outputs.length; coalition++) {
            outputs[coalition] = coalitionOutput(model, point, baseline, coalition);
            coalitions.setReal(coalition, 0, outputs[coalition]);
        }
        double prediction = outputs[outputs.length - 1];
        double gap = prediction - outputs[0];
        t.set("baseline output", outputs[0]);
        t.set("prediction", prediction);
        t.set("prediction - baseline output", gap);
        t.note("Each ordering adds the features to the baseline one at a time; a feature is credited with the change in output when it joins");

        Walk walk = new Walk(t, names, outputs, coalitions);
        if (samples > 0) {
            Prng prng = new Prng(input.get("seed").asLong());
            for (int n = 0; n < samples; n++) {
                List<Integer> order = firstOrdering(count);
                prng.shuffle(order);
                walk.take(order);
            }
        } else {
            List<Integer> order = firstOrdering(count);
            do {
                walk.take(order);
            } while (nextOrdering(order));
        }

        double[] values = walk.averages();
        double total = 0.0;
        for (int i = 0; i < count; i++) {
            features.setReal(i, 2, values[i]);
            total += values[i];
        }
        t.set("sum of values", total);

        if (samples > 0) {
            double[] exact = exactValues(outputs, count);
            int worst = 0;
            for (int i = 0; i < count; i++) {
                features.setReal(i, 3, exact[i]);
                if (Math.abs(values[i] - exact[i]) > Math.abs(values[worst] - exact[worst])) {
                    worst = i;
                }
            }
            double error = Math.abs(values[worst] - exact[worst]);
            t.set("largest error", error);
            if (error > SAME) {
                features.mark(worst, 2, "target");
                t.note(samples + " sampled orderings still add up to the gap exactly, because every single ordering does; the split between features is what is off, most for " + names.get(worst));
            } else {
                t.note(samples + " sampled orderings happen to give the exact values here");
            }
            return;
        }

        boolean twins = false;
        for (int a = 0; a < count; a++) {
            for (int b = a + 1; b < count; b++) {
                if (interchangeable(outputs, count, a, b) && Math.abs(values[a]) > SAME) {
                    features.mark(a, 2, "done");
                    features.mark(b, 2, "done");
                    twins = true;
                    t.note(names.get(a) + " and " + names.get(b) + " add the same amount to every coalition that has neither, so they get equal credit");
                }
            }
        }
        if (!walk.orderMatters) {
            t.note("Every ordering gives each feature the same contribution: with no interactions in the model, order does not matter");
        } else if (!twins) {
            t.note("What a feature adds depends on who joined before it; its Shapley value is the average over all " + walk.seen + " orderings");
        }
        if (Math.abs(total - gap) <= SAME) {
            t.note("The values add up to the prediction minus the baseline output: nothing is left over and nothing is counted twice");
        }
    }
}

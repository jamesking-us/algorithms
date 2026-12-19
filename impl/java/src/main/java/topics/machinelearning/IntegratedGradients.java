// Integrated gradients: credit each input feature with its share of the change in a model's output.
//
// The plain gradient says how the output moves for a tiny change at the input itself, and says nothing when the
// model is saturated there. Integrated gradients walks a straight line from a baseline input to the real one, takes
// the gradient at m points along it, and credits feature i with (x_i - baseline_i) times the average gradient: a
// Riemann sum for the integral of the gradient along the path. The credits add up to f(x) - f(baseline).
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class IntegratedGradients {
    private IntegratedGradients() {}

    /**
     * f(x) = link(bias + Σ weight·(the product of the inputs the term names)), with the identity or the sigmoid as the
     * link. Small enough that its gradient can be written out by hand.
     */
    static final class Model {
        private final double bias;
        private final double[] weights;
        private final int[][] members;
        private final boolean sigmoid;

        Model(Json spec) {
            bias = spec.get("bias").asDouble();
            List<Json> terms = spec.get("terms").asList();
            weights = new double[terms.size()];
            members = new int[terms.size()][];
            for (int k = 0; k < terms.size(); k++) {
                weights[k] = terms.get(k).get("weight").asDouble();
                members[k] = terms.get(k).get("of").asIntArray();
            }
            sigmoid = spec.get("link").asString().equals("sigmoid");
        }

        double inner(double[] x) {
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

        double output(double[] x) {
            double z = inner(x);
            return sigmoid ? Fmath.sigmoid(z) : z;
        }

        /** ∂f/∂x_i for every feature: the chain rule through the link, then each term's other factors. */
        double[] gradient(double[] x) {
            double[] slopes = new double[x.length];
            for (int k = 0; k < weights.length; k++) {
                for (int i : members[k]) {
                    double product = weights[k];
                    for (int other : members[k]) {
                        if (other != i) {
                            product *= x[other];
                        }
                    }
                    slopes[i] += product;
                }
            }
            if (sigmoid) {
                double s = Fmath.sigmoid(inner(x));
                for (int i = 0; i < x.length; i++) {
                    slopes[i] *= s * (1.0 - s);
                }
            }
            return slopes;
        }
    }

    /** A non-negative number as text with three decimals, the same in every language. */
    static String threePlaces(double x) {
        int thousandths = (int) (x * 1000.0 + 0.5);
        return (thousandths / 1000) + "." + (thousandths / 100 % 10) + (thousandths / 10 % 10) + (thousandths % 10);
    }

    static long factorial(int n) {
        long result = 1;
        for (int k = 2; k <= n; k++) {
            result *= k;
        }
        return result;
    }

    /** Exact Shapley values against the same baseline, by the weighted sum over coalitions, for comparison. */
    static double[] shapley(Model model, double[] point, double[] baseline) {
        int n = point.length;
        double[] outputs = new double[1 << n];
        for (int coalition = 0; coalition < (1 << n); coalition++) {
            double[] mixed = new double[n];
            for (int i = 0; i < n; i++) {
                mixed[i] = ((coalition >> i) & 1) == 1 ? point[i] : baseline[i];
            }
            outputs[coalition] = model.output(mixed);
        }
        double[] values = new double[n];
        for (int i = 0; i < n; i++) {
            for (int coalition = 0; coalition < (1 << n); coalition++) {
                if (((coalition >> i) & 1) == 1) {
                    continue;
                }
                int size = 0;
                for (int j = 0; j < n; j++) {
                    size += (coalition >> j) & 1;
                }
                double share = (double) (factorial(size) * factorial(n - size - 1)) / factorial(n);
                values[i] += share * (outputs[coalition | (1 << i)] - outputs[coalition]);
            }
        }
        return values;
    }

    /**
     * The midpoint rule: the gradient at the middle of each of m equal pieces of the path, alpha = 0.5/m, 1.5/m, ...,
     * (m - 0.5)/m of the way from the baseline to the input.
     */
    static double[] integratedGradients(Model model, double[] point, double[] baseline, int steps, List<String> names,
            TracedPlot path, String pathSeries, TracedPlot soFar) {
        int n = point.length;
        double[] sums = new double[n];
        for (int k = 1; k <= steps; k++) {
            double alpha = (k - 0.5) / steps;
            double[] between = new double[n];
            for (int i = 0; i < n; i++) {
                between[i] = baseline[i] + alpha * (point[i] - baseline[i]);
            }
            double[] slopes = model.gradient(between);
            path.add(pathSeries, alpha, model.output(between));
            for (int i = 0; i < n; i++) {
                sums[i] += slopes[i];
                soFar.add(names.get(i), alpha, (point[i] - baseline[i]) * sums[i] / steps);
            }
        }
        double[] credits = new double[n];
        for (int i = 0; i < n; i++) {
            credits[i] = (point[i] - baseline[i]) * sums[i] / steps;
        }
        return credits;
    }

    private static double magnitude(double x) {
        return x >= 0.0 ? x : -x;
    }

    private static double[] numbers(Json values) {
        List<Json> list = values.asList();
        double[] out = new double[list.size()];
        for (int i = 0; i < out.length; i++) {
            out[i] = list.get(i).asDouble();
        }
        return out;
    }

    public static void run(Json input, Tracer t) {
        List<String> names = new ArrayList<>();
        for (Json name : input.get("features").asList()) {
            names.add(name.asString());
        }
        int n = names.size();
        Model model = new Model(input.get("model"));
        double[] point = numbers(input.get("point"));
        List<Json> baselines = input.get("baselines").asList();
        int steps = input.get("steps").asInt();
        t.legend("target", "Gradient near zero, feature still matters");

        List<String> columns = new ArrayList<>(List.of("input", "gradient", "grad x input"));
        List<String> series = new ArrayList<>();
        for (Json b : baselines) {
            String label = b.get("name").asString();
            columns.add("baseline " + label);
            columns.add("IG from " + label);
            columns.add("Shapley from " + label);
            series.add("from " + label);
        }
        TracedGrid table = t.table("features", names, columns);
        double[] slopes = model.gradient(point);
        double plain = 0.0;
        for (int i = 0; i < n; i++) {
            table.setReal(i, 0, point[i]);
            table.setReal(i, 1, slopes[i]);
            table.setReal(i, 2, slopes[i] * point[i]);
            plain += slopes[i] * point[i];
        }
        t.set("sum of grad x input", plain);
        double prediction = model.output(point);
        t.set("f(input)", prediction);

        TracedPlot path = t.plot("along the path", series, "alpha", "model output");
        path.reference("f(input)", prediction);
        t.note("Gradient times input uses the slope at the input alone. Integrated gradients averages the slope at "
                + steps + " points on the straight path from a baseline");

        for (int c = 0; c < baselines.size(); c++) {
            double[] baseline = numbers(baselines.get(c).get("values"));
            String name = baselines.get(c).get("name").asString();
            int column = 3 + 3 * c;
            for (int i = 0; i < n; i++) {
                table.setReal(i, column, baseline[i]);
            }
            double start = model.output(baseline);
            path.reference("f(" + name + ")", start);
            TracedPlot soFar = t.plot("attribution from " + name, names, "alpha", "attribution so far");
            double[] credits = integratedGradients(model, point, baseline, steps, names, path, "from " + name, soFar);
            double[] values = shapley(model, point, baseline);
            double total = 0.0;
            for (int i = 0; i < n; i++) {
                table.setReal(i, column + 1, credits[i]);
                table.setReal(i, column + 2, values[i]);
                total += credits[i];
            }
            double gap = prediction - start;
            t.set("f(input) - f(" + name + ")", gap);
            t.set("sum of IG from " + name, total);
            double error = total >= gap ? total - gap : gap - total;
            if (error <= 0.01 * magnitude(gap) + 1e-9) {
                t.note("From " + name + ": the attributions add up to f(input) - f(" + name + "), as completeness promises");
            } else {
                t.note("From " + name + ": the attributions miss f(input) - f(" + name + ") by " + threePlaces(error) + ": "
                        + steps + " steps are too few for this path");
            }
            int flat = 0;
            for (int i = 0; i < n; i++) {
                double change = slopes[i] * point[i];
                if (magnitude(change) < 0.01 && magnitude(credits[i]) >= 0.05) {
                    table.mark(i, 2, "target");
                    table.mark(i, column + 1, "target");
                    flat++;
                }
            }
            double miss = plain >= gap ? plain - gap : gap - plain;
            if (c == 0 && flat == 0 && miss > 0.01 * magnitude(gap) + 1e-9) {
                t.note("Gradient times input adds up to something else than f(input) - f(" + name
                        + "): it carries no such guarantee");
            }
            if (flat > 0) {
                t.note("The model is saturated at the input: the gradient is almost flat there, so gradient times input gives "
                        + flat + " of the " + n
                        + " features almost no credit, though the path shows the output climbing as they move");
            }
        }
    }
}

// Superposition: a layer with 2 hidden numbers learns to carry more than 2 features, if the features are sparse.
//
// The toy model squeezes n features through 2 hidden dimensions and back: h = W·x, then x' = ReLU(Wᵀ·h + b).
// Column i of W is the direction feature i is given on the plane. Gradient descent with momentum trains W and
// b on examples in which each feature is absent with probability `sparsity`, to rebuild every feature, each
// weighted by its importance. Nothing tells the model how to arrange the directions: the pentagon is learned.
package topics.machinelearning;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Superposition {
    private Superposition() {}

    /** Each feature is 0 with probability `sparsity`, and otherwise uniform between 0 and 1. */
    static double[][] makeExamples(Prng prng, int count, int features, double sparsity) {
        double[][] examples = new double[count][features];
        for (int n = 0; n < count; n++) {
            for (int i = 0; i < features; i++) {
                double value = prng.nextDouble();
                double keep = prng.nextDouble();
                examples[n][i] = keep >= sparsity ? value : 0.0;
            }
        }
        return examples;
    }

    /** W has one row per hidden dimension and one column per feature; b has one bias per feature. */
    static final class ToyModel {
        final double[][] w;
        final double[] b;
        private final double[][] wVelocity;
        private final double[] bVelocity;

        ToyModel(int features, int hidden, Prng prng, double scale) {
            w = new double[hidden][features];
            for (int k = 0; k < hidden; k++) {
                for (int i = 0; i < features; i++) {
                    w[k][i] = prng.nextGaussian() * scale;
                }
            }
            b = new double[features];
            wVelocity = new double[hidden][features];
            bVelocity = new double[features];
        }

        /** h = W·x: every feature present adds its own direction, scaled by its value. */
        double[] squeeze(double[] x) {
            double[] h = new double[w.length];
            for (int k = 0; k < w.length; k++) {
                double total = 0.0;
                for (int i = 0; i < x.length; i++) {
                    total += w[k][i] * x[i];
                }
                h[k] = total;
            }
            return h;
        }

        /** Wᵀ·h + b: how far h reaches along each feature's direction, plus that feature's bias. */
        double[] scores(double[] h) {
            double[] z = new double[b.length];
            for (int i = 0; i < b.length; i++) {
                double total = b[i];
                for (int k = 0; k < h.length; k++) {
                    total += w[k][i] * h[k];
                }
                z[i] = total;
            }
            return z;
        }

        /** x' = ReLU(Wᵀ·W·x + b). The ReLU throws away small negative leftovers from other features. */
        double[] rebuild(double[] x) {
            double[] y = scores(squeeze(x));
            for (int i = 0; i < y.length; i++) {
                if (!(y[i] > 0.0)) {
                    y[i] = 0.0;
                }
            }
            return y;
        }

        /** The squared error of the rebuilt features, each weighted by its importance, averaged over examples. */
        double loss(double[][] examples, double[] importance) {
            double total = 0.0;
            for (double[] x : examples) {
                double[] y = rebuild(x);
                for (int i = 0; i < x.length; i++) {
                    total += importance[i] * (y[i] - x[i]) * (y[i] - x[i]);
                }
            }
            return total / examples.length;
        }

        /** One step of gradient descent with momentum on all the examples. */
        void step(double[][] examples, double[] importance, double rate, double momentum) {
            int features = b.length;
            int hidden = w.length;
            double[][] wSlope = new double[hidden][features];
            double[] bSlope = new double[features];
            double[] delta = new double[features];
            for (double[] x : examples) {
                double[] h = squeeze(x);
                double[] z = scores(h);
                // The slope of the loss at each output; a ReLU that is switched off passes nothing back.
                for (int i = 0; i < features; i++) {
                    delta[i] = z[i] > 0.0 ? 2.0 * importance[i] * (z[i] - x[i]) : 0.0;
                }
                for (int i = 0; i < features; i++) {
                    bSlope[i] += delta[i];
                }
                for (int k = 0; k < hidden; k++) {
                    double back = 0.0; // the error as seen from hidden dimension k
                    for (int i = 0; i < features; i++) {
                        back += w[k][i] * delta[i];
                    }
                    for (int i = 0; i < features; i++) {
                        // W is used twice: to read h out (h[k] * delta[i]) and to write it (back * x[i]).
                        wSlope[k][i] += h[k] * delta[i] + back * x[i];
                    }
                }
            }
            int count = examples.length;
            for (int k = 0; k < hidden; k++) {
                for (int i = 0; i < features; i++) {
                    wVelocity[k][i] = momentum * wVelocity[k][i] - rate * wSlope[k][i] / count;
                    w[k][i] += wVelocity[k][i];
                }
            }
            for (int i = 0; i < features; i++) {
                bVelocity[i] = momentum * bVelocity[i] - rate * bSlope[i] / count;
                b[i] += bVelocity[i];
            }
        }

        /** (WᵀW)[i][j]: how strongly feature j shows up in the output for feature i. */
        double overlap(int i, int j) {
            double total = 0.0;
            for (double[] row : w) {
                total += row[i] * row[j];
            }
            return total;
        }
    }

    private static List<double[]> fromOrigin(double x, double y) {
        return List.of(new double[] {0.0, 0.0}, new double[] {x, y});
    }

    /** Each feature's direction as a point with a line from the origin. */
    private static void draw(ToyModel model, List<String> names, TracedPlane plane, List<Integer> points) {
        for (int i = 0; i < points.size(); i++) {
            double x = model.w[0][i];
            double y = model.w[1][i];
            plane.move(points.get(i), x, y);
            plane.path(names.get(i), fromOrigin(x, y), false, null);
        }
    }

    /** Features whose direction is at least half a unit long: the model rebuilds these. */
    static int countKept(ToyModel model) {
        int kept = 0;
        for (int i = 0; i < model.b.length; i++) {
            if (model.overlap(i, i) >= 0.25) {
                kept++;
            }
        }
        return kept;
    }

    /** x rounded to two decimals, so that the table shows short numbers. */
    static double twoDecimals(double x) {
        double scaled = x * 100.0;
        long whole = scaled >= 0.0 ? (long) (scaled + 0.5) : -(long) (-scaled + 0.5);
        return whole / 100.0;
    }

    /** W transpose W, and the biases in a last column. */
    private static void showOverlap(ToyModel model, TracedGrid table) {
        int features = model.b.length;
        for (int i = 0; i < features; i++) {
            for (int j = 0; j < features; j++) {
                table.setReal(i, j, twoDecimals(model.overlap(i, j)));
            }
            table.setReal(i, features, twoDecimals(model.b[i]));
        }
    }

    public static void run(Json input, Tracer t) {
        List<String> names = new ArrayList<>();
        for (Json name : input.get("names").asList()) {
            names.add(name.asString());
        }
        int features = names.size();
        double[] importance = new double[features];
        for (int i = 0; i < features; i++) {
            importance[i] = input.get("importance").get(i).asDouble();
        }
        double sparsity = input.get("sparsity").asDouble();
        Prng prng = new Prng(input.get("seed").asLong());
        double[][] examples = makeExamples(prng, input.get("examples").asInt(), features, sparsity);
        ToyModel model = new ToyModel(features, 2, prng, input.get("start").asDouble());

        TracedPlane plane = t.plane("directions", input.get("plane"));
        List<Integer> points = new ArrayList<>();
        for (int i = 0; i < features; i++) {
            int point = plane.add(model.w[0][i], model.w[1][i], names.get(i), "dot");
            plane.group(point, i);
            plane.path(names.get(i), fromOrigin(model.w[0][i], model.w[1][i]), false, null);
            points.add(point);
        }
        TracedPlot chart = t.plot("loss", List.of("loss"), "epoch", "weighted squared error");
        t.set("sparsity", sparsity);
        t.set("epoch", 0);
        chart.add("loss", 0, model.loss(examples, importance));

        int epochs = input.get("epochs").asInt();
        int every = input.get("every").asInt();
        double rate = input.get("rate").asDouble();
        double momentum = input.get("momentum").asDouble();
        for (int epoch = 1; epoch <= epochs; epoch++) {
            model.step(examples, importance, rate, momentum);
            if (epoch % every == 0 || epoch == epochs) {
                t.set("epoch", epoch);
                draw(model, names, plane, points);
                chart.add("loss", epoch, model.loss(examples, importance));
            }
        }

        // W transpose W: 1 on the diagonal means the feature is rebuilt, anything off it is interference.
        List<String> columns = new ArrayList<>(names);
        columns.add("bias");
        TracedGrid table = t.table("overlap", names, columns);
        showOverlap(model, table);
        int kept = countKept(model);
        t.set("features kept", kept);
        if (kept > 2) {
            t.note(kept + " features share 2 dimensions: they cannot all be at right angles, so some of them overlap");
        } else {
            t.note(kept + " of " + features + " features keep a direction; the others are left with almost none");
        }
    }
}

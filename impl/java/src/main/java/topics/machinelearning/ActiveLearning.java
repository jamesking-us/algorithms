// Active learning: let the model choose which points to have labelled, one at a time.
//
// A pool of points starts unlabelled except for one point of each class. Each round a logistic regression is fitted
// to the labelled points and asks for one more label. Uncertainty sampling asks for the unlabelled point the model is
// least sure about: the one nearest its boundary. Random sampling, run alongside on the same pool, asks for any
// unlabelled point. Labels come from the pool's hidden classes: the stand-in for a person answering.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.PlotOptions;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ActiveLearning {
    private ActiveLearning() {}

    /** The pool: each point's position and its hidden class. */
    static final class Pool {
        final List<Double> xs = new ArrayList<>();
        final List<Double> ys = new ArrayList<>();
        final List<Integer> labels = new ArrayList<>();

        int size() {
            return xs.size();
        }
    }

    /** Points scattered around each cluster's centre, each with its cluster's class. */
    static Pool makePool(Prng prng, Json clusters) {
        Pool pool = new Pool();
        for (Json cluster : clusters.asList()) {
            int count = cluster.get("count").asInt();
            double spread = cluster.get("spread").asDouble();
            for (int n = 0; n < count; n++) {
                double dx = prng.nextGaussian();
                double dy = prng.nextGaussian();
                pool.xs.add(cluster.get("x").asDouble() + spread * dx);
                pool.ys.add(cluster.get("y").asDouble() + spread * dy);
                pool.labels.add(cluster.get("label").asInt());
            }
        }
        return pool;
    }

    /**
     * Logistic regression by gradient descent from zero: [bias, weight on x, weight on y]. A small penalty on the two
     * weights keeps them finite when the labelled points can be split perfectly.
     */
    static double[] fit(Pool pool, List<Integer> chosen, int steps, double rate, double penalty) {
        double[] w = {0.0, 0.0, 0.0};
        for (int step = 0; step < steps; step++) {
            double[] slope = {0.0, 0.0, 0.0};
            for (int k : chosen) {
                double x = pool.xs.get(k);
                double y = pool.ys.get(k);
                double error = Fmath.sigmoid(w[0] + w[1] * x + w[2] * y) - pool.labels.get(k);
                slope[0] += error;
                slope[1] += error * x;
                slope[2] += error * y;
            }
            w[0] -= rate * slope[0] / chosen.size();
            w[1] -= rate * (slope[1] / chosen.size() + penalty * w[1]);
            w[2] -= rate * (slope[2] / chosen.size() + penalty * w[2]);
        }
        return w;
    }

    /** The percentage of the whole pool the model classifies correctly. */
    static int accuracy(double[] w, Pool pool) {
        int right = 0;
        for (int k = 0; k < pool.size(); k++) {
            if ((w[0] + w[1] * pool.xs.get(k) + w[2] * pool.ys.get(k) >= 0.0) == (pool.labels.get(k) == 1)) {
                right++;
            }
        }
        return 100 * right / pool.size();
    }

    /** Where the line bias + a·x + b·y = 0 crosses the edges of the plane: the first two crossings found. */
    static List<double[]> boundary(double[] w, TracedPlane plane) {
        List<double[]> ends = new ArrayList<>();
        if (w[2] != 0.0) {
            for (double x : new double[] {plane.xMin(), plane.xMax()}) {
                double y = -(w[0] + w[1] * x) / w[2];
                if (plane.yMin() <= y && y <= plane.yMax()) {
                    ends.add(new double[] {x, y});
                }
            }
        }
        if (w[1] != 0.0) {
            for (double y : new double[] {plane.yMin(), plane.yMax()}) {
                double x = -(w[0] + w[2] * y) / w[1];
                if (plane.xMin() < x && x < plane.xMax()) {
                    ends.add(new double[] {x, y});
                }
            }
        }
        return ends.size() > 2 ? new ArrayList<>(ends.subList(0, 2)) : ends;
    }

    /** The unlabelled point closest to the boundary: the smallest |bias + a·x + b·y| (the first on a tie). */
    static int mostUncertain(double[] w, Pool pool, boolean[] labelled) {
        int best = -1;
        double bestMargin = 0.0;
        for (int k = 0; k < pool.size(); k++) {
            if (labelled[k]) {
                continue;
            }
            double margin = w[0] + w[1] * pool.xs.get(k) + w[2] * pool.ys.get(k);
            margin = margin >= 0.0 ? margin : -margin;
            if (best < 0 || margin < bestMargin) {
                best = k;
                bestMargin = margin;
            }
        }
        return best;
    }

    /** An unlabelled point chosen at random. */
    static int anyUnlabelled(Prng prng, boolean[] labelled) {
        List<Integer> left = new ArrayList<>();
        for (int k = 0; k < labelled.length; k++) {
            if (!labelled[k]) {
                left.add(k);
            }
        }
        return left.get(prng.nextInt(left.size()));
    }

    public static void run(Json input, Tracer t) {
        Prng prng = new Prng(input.get("seed").asLong());
        Pool pool = makePool(prng, input.get("clusters"));
        int steps = input.get("steps").asInt();
        double rate = input.get("rate").asDouble();
        double penalty = input.get("penalty").asDouble();
        int queries = input.get("queries").asInt();
        int size = pool.size();
        t.legend("done", "Asked by uncertainty sampling");
        t.legend("frontier", "Asked by random sampling");

        TracedPlane plane = t.plane("pool", input.get("plane"));
        for (int k = 0; k < size; k++) {
            plane.add(pool.xs.get(k), pool.ys.get(k));
        }
        TracedPlot chart = t.plot("accuracy on the pool", List.of("uncertainty", "random"), "labels", "accuracy %",
                new PlotOptions().yRange(0, 100));
        List<Integer> all = new ArrayList<>();
        for (int k = 0; k < size; k++) {
            all.add(k);
        }
        double[] everything = fit(pool, all, steps, rate, penalty);
        int best = accuracy(everything, pool);
        chart.reference("every label", best);

        // Both strategies start from the same two labels: the first point of each class.
        int[] first = {pool.labels.indexOf(0), pool.labels.indexOf(1)};
        List<List<Integer>> asked = List.of(new ArrayList<>(), new ArrayList<>());
        boolean[][] labelled = new boolean[2][size];
        for (int k : first) {
            asked.get(0).add(k);
            asked.get(1).add(k);
        }
        for (int k : first) {
            labelled[0][k] = true;
            labelled[1][k] = true;
            plane.group(k, pool.labels.get(k));
            plane.mark(k, "done");
        }
        String[] names = {"uncertainty", "random"};
        int[] reached = {0, 0}; // how many labels each strategy needed to come within 2 points of the every-label model
        t.note("One labelled point of each class to start. Each round both strategies fit a logistic regression and ask"
                + " for one more label");
        for (int round = 0; round <= queries; round++) {
            for (int s = 0; s < 2; s++) {
                double[] w = fit(pool, asked.get(s), steps, rate, penalty);
                plane.path(names[s] + " boundary", boundary(w, plane), false, s == 0 ? "path" : "frontier");
                int score = accuracy(w, pool);
                chart.add(names[s], asked.get(s).size(), score);
                if (reached[s] == 0 && score >= best - 2) {
                    reached[s] = asked.get(s).size();
                }
                if (round == queries) {
                    continue;
                }
                int k = s == 0 ? mostUncertain(w, pool, labelled[s]) : anyUnlabelled(prng, labelled[s]);
                labelled[s][k] = true;
                asked.get(s).add(k);
                plane.group(k, pool.labels.get(k));
                if (s == 0 || !labelled[0][k]) {
                    plane.mark(k, s == 0 ? "done" : "frontier");
                }
            }
            t.set("labels", asked.get(0).size());
        }

        String every = "the model given every label (" + best + "%)";
        if (reached[0] > 0 && reached[1] > 0) {
            t.note("Within 2 points of " + every + ": uncertainty sampling after " + reached[0]
                    + " labels, random sampling after " + reached[1]);
        } else if (reached[1] > 0) {
            t.note("Random sampling comes within 2 points of " + every + " after " + reached[1]
                    + " labels; uncertainty sampling never does. Asking only near its own boundary, it never learns what"
                    + " it does not know");
        } else if (reached[0] > 0) {
            t.note("Uncertainty sampling comes within 2 points of " + every + " after " + reached[0]
                    + " labels; random sampling never does");
        } else {
            t.note("Neither strategy comes within 2 points of " + every + " in " + asked.get(0).size() + " labels");
        }
    }
}

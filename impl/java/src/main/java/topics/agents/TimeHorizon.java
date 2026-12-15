// Time horizon: every task has a length (how long it takes a skilled person, in minutes) and an outcome
// (the system passed or failed). Fit a logistic curve of success against the logarithm of the length by
// gradient descent, and read off the length at which the curve crosses 50 percent: the system's 50% time
// horizon.
package topics.agents;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class TimeHorizon {
    private TimeHorizon() {}

    private static final double LN2 = 0.6931471805599453;
    private static final int EPOCHS = 300;
    private static final double RATE = 0.5;
    private static final String[] STATE = {"target", "frontier"}; // the first and the second system's curves

    /** The fitted curve: p(pass) = sigmoid(bias + slope * (x - centre)). */
    public record Fit(double centre, double bias, double slope) {}

    /** The length on a log scale: log2 of the minutes, so one unit is a doubling. */
    public static double doublings(double minutes) {
        return Fmath.log(minutes) / LN2;
    }

    /** The average of -log(probability the curve gave to what happened). */
    public static double logLoss(double[] xs, int[] passed, double centre, double bias, double slope) {
        double total = 0.0;
        for (int i = 0; i < xs.length; i++) {
            double z = bias + slope * (xs[i] - centre);
            double margin = passed[i] == 1 ? z : -z;
            total += Fmath.log(1.0 + Fmath.exp(-margin));
        }
        return total / xs.length;
    }

    /** The fitted probability of success, sampled across the plane. */
    private static List<double[]> curve(TracedPlane plane, double centre, double bias, double slope) {
        List<double[]> points = new ArrayList<>();
        for (int k = 0; k < 33; k++) {
            double x = plane.xMin() + (plane.xMax() - plane.xMin()) * k / 32;
            points.add(new double[] {x, Fmath.sigmoid(bias + slope * (x - centre))});
        }
        return points;
    }

    /**
     * Gradient descent on the log loss of p(pass) = sigmoid(bias + slope * (x - centre)), where x is the
     * log length and centre is the mean of the xs. Return centre, bias and slope.
     */
    public static Fit fit(String name, String state, double[] xs, int[] passed, TracedPlane plane, TracedPlot chart) {
        int n = xs.length;
        double centre = 0.0;
        for (double x : xs) {
            centre += x;
        }
        centre /= n;
        double bias = 0.0;
        double slope = 0.0;
        chart.add(name, 0, logLoss(xs, passed, centre, bias, slope));
        for (int epoch = 1; epoch <= EPOCHS; epoch++) {
            double gradBias = 0.0;
            double gradSlope = 0.0;
            for (int i = 0; i < n; i++) {
                double error = Fmath.sigmoid(bias + slope * (xs[i] - centre)) - passed[i];
                gradBias += error;
                gradSlope += error * (xs[i] - centre);
            }
            bias -= RATE * gradBias / n;
            slope -= RATE * gradSlope / n;
            if (epoch <= 10 || epoch % 10 == 0) { // every early step, then every tenth
                plane.path(name, curve(plane, centre, bias, slope), false, state);
                chart.add(name, epoch, logLoss(xs, passed, centre, bias, slope));
            }
        }
        return new Fit(centre, bias, slope);
    }

    /**
     * The log length at which the fitted curve crosses one half, or null if success does not fall with
     * length.
     */
    public static Double horizon(double centre, double bias, double slope) {
        if (slope >= 0.0) {
            return null;
        }
        return centre - bias / slope;
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("tasks", input.get("plane"));
        plane.path("50%", List.of(new double[] {plane.xMin(), 0.5}, new double[] {plane.xMax(), 0.5}), false, null);
        List<Json> systems = input.get("systems").asList();
        List<String> names = new ArrayList<>();
        for (Json system : systems) {
            names.add(system.get("name").asString());
        }
        TracedPlot chart = t.plot("log loss", names, "epoch", "log loss");
        for (int s = 0; s < systems.size(); s++) {
            String name = names.get(s);
            t.legend(STATE[s], name);
            List<Json> tasks = systems.get(s).get("tasks").asList();
            double[] xs = new double[tasks.size()];
            int[] passed = new int[tasks.size()];
            for (int i = 0; i < tasks.size(); i++) {
                double x = doublings(tasks.get(i).get(0).asInt());
                int outcome = tasks.get(i).get(1).asInt();
                // Passes sit along the top and fails along the bottom; the second system a little inside.
                int point = plane.add(x, outcome == 1 ? 1.0 - 0.06 * s : 0.06 * s);
                plane.mark(point, STATE[s]);
                xs[i] = x;
                passed[i] = outcome;
            }
            Fit model = fit(name, STATE[s], xs, passed, plane, chart);
            Double found = horizon(model.centre(), model.bias(), model.slope());
            double shortest = xs[0];
            double longest = xs[0];
            for (double x : xs) {
                if (x < shortest) {
                    shortest = x;
                }
                if (x > longest) {
                    longest = x;
                }
            }
            if (found == null || found > longest + 6.0 || found < shortest - 6.0) {
                t.note(name + ": the fitted curve does not cross 50% anywhere near these task lengths, "
                        + "so they give no horizon");
                continue;
            }
            double crossing = found;
            int minutes = (int) (Fmath.exp(crossing * LN2) + 0.5);
            if (plane.xMin() <= crossing && crossing <= plane.xMax()) {
                int marker = plane.add(crossing, 0.5, name + ": " + minutes + " min", "diamond");
                plane.mark(marker, STATE[s]);
            }
            t.set("horizon of " + name + " (minutes)", minutes);
            if (crossing > longest) {
                t.note(name + ": the curve crosses 50% at about " + minutes + " minutes, beyond the longest task "
                        + "tried. That is an extrapolation: the suite needs longer tasks to pin it down");
            } else if (crossing < shortest) {
                t.note(name + ": the curve crosses 50% at about " + minutes + " minutes, below the shortest task "
                        + "tried. That is an extrapolation: the suite needs shorter tasks to pin it down");
            } else {
                t.note(name + ": the curve crosses 50% at about " + minutes + " minutes, its 50% time horizon");
            }
        }
    }
}

// Cross-entropy method: sample from a Gaussian, keep the best samples, refit the Gaussian to them, repeat.
package topics.optimization;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class CrossEntropyMethod {
    private CrossEntropyMethod() {}

    /** One hill of the landscape: its centre, its height and how wide it spreads. */
    public record Hill(double cx, double cy, double tall, double wide) {}

    private static final int OUTLINE = 24; // corners of the polygon drawn for the Gaussian's outline

    /** The landscape: a sum of smooth hills. Higher is better. */
    public static double height(List<Hill> hills, double x, double y) {
        double total = 0.0;
        for (Hill hill : hills) {
            double dx = x - hill.cx();
            double dy = y - hill.cy();
            total += hill.tall() * Fmath.exp(-(dx * dx + dy * dy) / (2.0 * hill.wide() * hill.wide()));
        }
        return total;
    }

    /**
     * The square root by Newton's iteration, written out so that all four languages get the same digits.
     * Starting above the root, each step at least halves the distance to it, and 60 steps are plenty for the
     * spreads and radii met here. In your own code, call Math.sqrt.
     */
    public static double squareRoot(double value) {
        if (value <= 0.0) {
            return 0.0;
        }
        double root = (value + 1.0) / 2.0; // never below the true root
        for (int step = 0; step < 60; step++) {
            root = (root + value / root) / 2.0;
        }
        return root;
    }

    /** Two independent standard normal numbers from two uniform ones (the Box-Muller transform). */
    public static double[] gaussianPair(Prng prng) {
        double u = 1.0 - prng.nextDouble(); // in (0, 1], so its logarithm is finite
        double v = prng.nextDouble();
        double radius = squareRoot(-2.0 * Fmath.log(u));
        double angle = 2.0 * Fmath.PI * v;
        return new double[] {radius * Fmath.cos(angle), radius * Fmath.sin(angle)};
    }

    /** The ellipse two spreads out from the mean along each axis: most samples land inside it. */
    private static List<double[]> outline(double mx, double my, double sx, double sy) {
        List<double[]> points = new ArrayList<>();
        for (int k = 0; k < OUTLINE; k++) {
            double angle = 2.0 * Fmath.PI * k / OUTLINE;
            points.add(new double[] {mx + 2.0 * sx * Fmath.cos(angle), my + 2.0 * sy * Fmath.sin(angle)});
        }
        return points;
    }

    /** Sample numbers from the highest value to the lowest. Of equal values the earlier sample comes first. */
    public static int[] bestFirst(List<Double> values) {
        int[] order = new int[values.size()];
        for (int i = 0; i < order.length; i++) {
            order[i] = i;
        }
        for (int i = 1; i < order.length; i++) {
            for (int k = i; k > 0 && values.get(order[k]) > values.get(order[k - 1]); k--) {
                int swap = order[k];
                order[k] = order[k - 1];
                order[k - 1] = swap;
            }
        }
        return order;
    }

    /** Run the given number of generations. Return the final mean, as {x, y}. */
    public static double[] crossEntropy(TracedPlane plane, TracedPlot chart, Tracer t, List<Hill> hills, double[] mean,
            double[] spread, int samples, int elite, double smoothing, int generations, Prng prng) {
        double mx = mean[0];
        double my = mean[1];
        double sx = spread[0];
        double sy = spread[1];
        int centre = plane.add(mx, my, "mean", "diamond");
        plane.path("two spreads", outline(mx, my, sx, sy), true, "frontier");
        List<Integer> population = new ArrayList<>();

        for (int generation = 1; generation <= generations; generation++) {
            t.set("generation", generation);
            plane.removeAll(population);
            // Sample a generation from the current Gaussian, kept on the map.
            population = new ArrayList<>();
            List<Double> values = new ArrayList<>();
            for (int s = 0; s < samples; s++) {
                double[] z = gaussianPair(prng);
                double x = Math.min(Math.max(mx + sx * z[0], plane.xMin()), plane.xMax());
                double y = Math.min(Math.max(my + sy * z[1], plane.yMin()), plane.yMax());
                population.add(plane.add(x, y));
                values.add(height(hills, x, y));
            }

            // Keep the elite: the best `elite` samples.
            int[] order = bestFirst(values);
            List<Integer> chosenPoints = new ArrayList<>();
            List<Integer> otherPoints = new ArrayList<>();
            for (int k = 0; k < samples; k++) {
                (k < elite ? chosenPoints : otherPoints).add(population.get(order[k]));
            }
            plane.markAll(chosenPoints, "done");
            plane.markAll(otherPoints, "rejected");
            chart.add("best sample", generation, values.get(order[0]));

            // Refit: the mean and spread of the elite, blended with the old ones by the smoothing weight.
            double sumX = 0.0;
            double sumY = 0.0;
            for (int k = 0; k < elite; k++) {
                sumX += plane.x(population.get(order[k]));
                sumY += plane.y(population.get(order[k]));
            }
            double fitX = sumX / elite;
            double fitY = sumY / elite;
            double squareX = 0.0;
            double squareY = 0.0;
            for (int k = 0; k < elite; k++) {
                double dx = plane.x(population.get(order[k])) - fitX;
                double dy = plane.y(population.get(order[k])) - fitY;
                squareX += dx * dx;
                squareY += dy * dy;
            }
            mx = smoothing * fitX + (1.0 - smoothing) * mx;
            my = smoothing * fitY + (1.0 - smoothing) * my;
            sx = smoothing * squareRoot(squareX / elite) + (1.0 - smoothing) * sx;
            sy = smoothing * squareRoot(squareY / elite) + (1.0 - smoothing) * sy;
            plane.move(centre, mx, my);
            plane.path("two spreads", outline(mx, my, sx, sy), true, "frontier");
            t.set("spread x", sx);
            t.set("spread y", sy);
            chart.add("height at the mean", generation, height(hills, mx, my));
        }

        plane.mark(centre, "path");
        return new double[] {mx, my};
    }

    public static void run(Json input, Tracer t) {
        List<Hill> hills = new ArrayList<>();
        for (Json hill : input.get("hills").asList()) {
            hills.add(new Hill(hill.get(0).asDouble(), hill.get(1).asDouble(), hill.get(2).asDouble(),
                    hill.get(3).asDouble()));
        }
        TracedPlane plane = t.plane("landscape", input.get("plane"));
        plane.setField(33, 33, (x, y) -> height(hills, x, y), true);
        t.legend("done", "Elite");
        t.legend("rejected", "Not elite");
        t.legend("frontier", "Two spreads from the mean");
        TracedPlot chart = t.plot("progress", List.of("best sample", "height at the mean"), "generation", "height");
        double[] mean = {input.get("mean").get(0).asDouble(), input.get("mean").get(1).asDouble()};
        double[] spread = {input.get("spread").get(0).asDouble(), input.get("spread").get(1).asDouble()};
        crossEntropy(plane, chart, t, hills, mean, spread, input.get("samples").asInt(), input.get("elite").asInt(),
                input.get("smoothing").asDouble(), input.get("generations").asInt(), new Prng(input.get("seed").asLong()));
    }
}

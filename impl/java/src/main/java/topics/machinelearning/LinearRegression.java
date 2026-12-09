// Linear regression: fit the line y = w·x + b to points by gradient descent on the mean squared error.
package topics.machinelearning;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.Arrays;
import java.util.List;

public final class LinearRegression {
    private LinearRegression() {}

    /** A line y = w·x + b. */
    public record Line(double w, double b) {}

    /** The average of the squared vertical distances from the points to the line. */
    public static double meanSquaredError(double[] xs, double[] ys, double w, double b) {
        double total = 0.0;
        for (int i = 0; i < xs.length; i++) {
            double residual = (w * xs[i] + b) - ys[i];
            total += residual * residual;
        }
        return total / xs.length;
    }

    /** How fast the error grows as w grows, and as b grows. */
    private static Line gradient(double[] xs, double[] ys, double w, double b) {
        double sumW = 0.0;
        double sumB = 0.0;
        for (int i = 0; i < xs.length; i++) {
            double residual = (w * xs[i] + b) - ys[i];
            sumW += residual * xs[i];
            sumB += residual;
        }
        return new Line(2.0 * sumW / xs.length, 2.0 * sumB / xs.length);
    }

    /** The least-squares line worked out directly: w = covariance(x, y) / variance(x). */
    public static Line closedForm(double[] xs, double[] ys) {
        double sumX = 0.0;
        double sumY = 0.0;
        for (int i = 0; i < xs.length; i++) {
            sumX += xs[i];
            sumY += ys[i];
        }
        double meanX = sumX / xs.length;
        double meanY = sumY / xs.length;
        if (Arrays.stream(xs).min().getAsDouble() == Arrays.stream(xs).max().getAsDouble()) {
            return new Line(0.0, meanY); // every x is the same: no slope can be measured, so take the flat line
        }
        double covariance = 0.0;
        double variance = 0.0;
        for (int i = 0; i < xs.length; i++) {
            covariance += (xs[i] - meanX) * (ys[i] - meanY);
            variance += (xs[i] - meanX) * (xs[i] - meanX);
        }
        double w = covariance / variance;
        return new Line(w, meanY - w * meanX);
    }

    /** The two ends of y = w·x + b at the left and right edges of the plane. */
    private static List<double[]> ends(TracedPlane plane, double w, double b) {
        return List.of(
                new double[] {plane.xMin(), w * plane.xMin() + b},
                new double[] {plane.xMax(), w * plane.xMax() + b});
    }

    /** Start from a flat line and take {@code steps} steps downhill on the error. Return w and b. */
    public static Line linearRegression(TracedPlane plane, TracedPlot chart, Tracer t, double[] xs, double[] ys,
            double rate, int steps) {
        double w = 0.0;
        double b = 0.0;
        plane.path("fit", ends(plane, w, b), false, null);
        chart.add("error", 0, meanSquaredError(xs, ys, w, b));
        for (int step = 1; step <= steps; step++) {
            Line slope = gradient(xs, ys, w, b);
            w -= rate * slope.w();
            b -= rate * slope.b();
            plane.path("fit", ends(plane, w, b), false, null);
            t.set("w", w);
            t.set("b", b);
            chart.add("error", step, meanSquaredError(xs, ys, w, b));
        }
        return new Line(w, b);
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("data", input.get("plane"));
        List<Json> points = input.get("points").asList();
        double[] xs = new double[points.size()];
        double[] ys = new double[points.size()];
        for (int i = 0; i < xs.length; i++) {
            xs[i] = points.get(i).get(0).asDouble();
            ys[i] = points.get(i).get(1).asDouble();
        }
        for (int i = 0; i < xs.length; i++) {
            plane.add(xs[i], ys[i]);
        }
        TracedPlot chart = t.plot("error", List.of("error"), "step", "mean squared error");
        linearRegression(plane, chart, t, xs, ys, input.get("learning_rate").asDouble(), input.get("steps").asInt());
        if (input.get("compare").asBoolean()) {
            Line exact = closedForm(xs, ys);
            plane.path("exact", ends(plane, exact.w(), exact.b()), false, "path");
            t.set("exact w", exact.w());
            t.set("exact b", exact.b());
            t.note("The exact line is the least-squares answer worked out directly: compare its w and b with the fit");
        }
    }
}

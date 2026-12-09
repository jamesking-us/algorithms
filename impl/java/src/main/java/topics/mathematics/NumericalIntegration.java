// Trapezoid and Simpson's rules: estimate the area under a curve from its values at equally spaced points.
//
// The trapezoid rule joins neighbouring points with straight lines. Simpson's rule puts a parabola through
// each pair of panels. Halving the panels keeps every point already used, so only the new midpoints cost
// an evaluation.
package topics.mathematics;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class NumericalIntegration {
    private NumericalIntegration() {}

    /** sin x, or a polynomial whose coefficients[k] multiplies x to the power k. */
    public record Function(String kind, double[] coefficients) {
        public double at(double x) {
            if (kind.equals("sine")) {
                return Fmath.sin(x);
            }
            double total = 0.0;
            for (int k = coefficients.length - 1; k >= 0; k--) {
                total = total * x + coefficients[k];
            }
            return total;
        }

        /** The area from a to b worked out on paper: from the antiderivative, -cos x or the polynomial's. */
        public double exactIntegral(double a, double b) {
            if (kind.equals("sine")) {
                return Fmath.cos(a) - Fmath.cos(b);
            }
            return antiderivative(b) - antiderivative(a);
        }

        private double antiderivative(double x) {
            double total = 0.0;
            for (int k = coefficients.length - 1; k >= 0; k--) {
                total = total * x + coefficients[k] / (k + 1);
            }
            return total * x;
        }
    }

    /** h times (half the first value, every value in between, half the last). */
    public static double trapezoid(List<Double> ys, double h) {
        double total = (ys.get(0) + ys.get(ys.size() - 1)) / 2;
        for (int i = 1; i < ys.size() - 1; i++) {
            total += ys.get(i);
        }
        return total * h;
    }

    /** h/3 times the values weighted 1, 4, 2, 4, ..., 2, 4, 1. Needs an even number of panels. */
    public static double simpson(List<Double> ys, double h) {
        double total = ys.get(0) + ys.get(ys.size() - 1);
        for (int i = 1; i < ys.size() - 1; i++) {
            total += (i % 2 == 1 ? 4.0 : 2.0) * ys.get(i);
        }
        return total * h / 3;
    }

    /** log10 of the error, so that each step down the chart is one more correct digit. Zero counts as 1e-16. */
    public static double logError(double estimate, double exact) {
        return Fmath.log(Math.max(Math.abs(estimate - exact), 1e-16)) / Fmath.log(10.0);
    }

    /** The panels as one closed line: up each side, along each straight top, and back along the axis. */
    public static List<double[]> trapezoidOutline(List<Double> xs, List<Double> ys) {
        List<double[]> outline = new ArrayList<>();
        outline.add(new double[] {xs.get(0), 0.0});
        outline.add(new double[] {xs.get(0), ys.get(0)});
        for (int i = 1; i < xs.size(); i++) {
            outline.add(new double[] {xs.get(i), ys.get(i)});
            outline.add(new double[] {xs.get(i), 0.0});
            if (i < xs.size() - 1) {
                outline.add(new double[] {xs.get(i), ys.get(i)});
            }
        }
        return outline;
    }

    /** Each pair of panels topped by the parabola through its three points, drawn as eight short pieces. */
    public static List<double[]> simpsonOutline(List<Double> xs, List<Double> ys, double h) {
        List<double[]> outline = new ArrayList<>();
        outline.add(new double[] {xs.get(0), 0.0});
        outline.add(new double[] {xs.get(0), ys.get(0)});
        for (int i = 0; i < xs.size() - 2; i += 2) {
            double y0 = ys.get(i);
            double y1 = ys.get(i + 1);
            double y2 = ys.get(i + 2);
            for (int k = 1; k <= 8; k++) {
                double s = k / 4.0; // how far along the pair, in panels: 0 at its left end, 2 at its right
                double y = y0 * (s - 1) * (s - 2) / 2 - y1 * s * (s - 2) + y2 * s * (s - 1) / 2;
                outline.add(new double[] {xs.get(i) + s * h, y});
            }
            outline.add(new double[] {xs.get(i + 2), 0.0});
            if (i + 2 < xs.size() - 1) {
                outline.add(new double[] {xs.get(i + 2), ys.get(i + 2)});
            }
        }
        return outline;
    }

    /** Return the trapezoid and Simpson estimates with maxPanels panels, after showing every halving on the way. */
    public static double[] integrate(Function f, double a, double b, int maxPanels, TracedPlane plane, TracedGrid table,
            TracedPlot chart, Tracer t) {
        double exact = f.exactIntegral(a, b);
        t.set("exact area", exact);
        List<Double> xs = new ArrayList<>(List.of(a, b));
        List<Double> ys = new ArrayList<>(List.of(f.at(a), f.at(b)));
        plane.add(a, ys.get(0));
        plane.add(b, ys.get(1));
        int panels = 1;
        int column = 0;
        double[] estimates = {0.0, 0.0};
        while (panels < maxPanels) {
            panels *= 2;
            double h = (b - a) / panels;
            // Keep the old points and evaluate f only at the midpoints between them.
            List<Double> newXs = new ArrayList<>(List.of(a));
            List<Double> newYs = new ArrayList<>(List.of(ys.get(0)));
            for (int i = 1; i <= panels; i++) {
                if (i % 2 == 0) {
                    newXs.add(xs.get(i / 2));
                    newYs.add(ys.get(i / 2));
                } else {
                    double x = a + i * h;
                    double y = f.at(x);
                    int point = plane.add(x, y);
                    plane.probe(point);
                    newXs.add(x);
                    newYs.add(y);
                }
            }
            xs = newXs;
            ys = newYs;
            t.set("panels", panels);
            t.set("evaluations of f", panels + 1);
            double byTrapezoid = trapezoid(ys, h);
            plane.path("parabolas", List.of(), false, null);
            plane.path("trapezoids", trapezoidOutline(xs, ys), true, "frontier");
            table.setReal(0, column, byTrapezoid);
            table.setReal(1, column, Math.abs(byTrapezoid - exact));
            chart.add("trapezoid", panels, logError(byTrapezoid, exact));
            double bySimpson = simpson(ys, h);
            plane.path("parabolas", simpsonOutline(xs, ys, h), true, "path");
            table.setReal(2, column, bySimpson);
            table.setReal(3, column, Math.abs(bySimpson - exact));
            chart.add("Simpson", panels, logError(bySimpson, exact));
            estimates = new double[] {byTrapezoid, bySimpson};
            column++;
        }
        return estimates;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Trapezoids");
        t.legend("path", "Simpson's parabolas");
        double[] coefficients = new double[0];
        if (input.has("coefficients")) {
            List<Json> listed = input.get("coefficients").asList();
            coefficients = new double[listed.size()];
            for (int k = 0; k < coefficients.length; k++) {
                coefficients[k] = listed.get(k).asDouble();
            }
        }
        Function f = new Function(input.get("function").asString(), coefficients);
        double a = input.get("a").asDouble();
        double b = input.get("b").asDouble();
        int maxPanels = input.get("max_panels").asInt();
        TracedPlane plane = t.plane("curve", input.get("plane"));
        int samples = 64;
        List<double[]> curve = new ArrayList<>();
        for (int k = 0; k <= samples; k++) {
            double x = plane.xMin() + (plane.xMax() - plane.xMin()) * k / samples;
            curve.add(new double[] {x, f.at(x)});
        }
        plane.path("curve", curve, false, null);
        plane.path("axis", List.of(new double[] {plane.xMin(), 0.0}, new double[] {plane.xMax(), 0.0}), false, null);
        List<String> columns = new ArrayList<>();
        for (int panels = 2; panels <= maxPanels; panels *= 2) {
            columns.add(Integer.toString(panels));
        }
        TracedGrid table = t.table("estimates", List.of("trapezoid", "trapezoid error", "Simpson", "Simpson error"), columns);
        TracedPlot chart = t.plot("errors", List.of("trapezoid", "Simpson"), "panels", "log10 error");
        integrate(f, a, b, maxPanels, plane, table, chart, t);
    }
}

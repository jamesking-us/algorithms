package algoviz;

import java.util.ArrayList;
import java.util.List;
import java.util.function.DoubleBinaryOperator;

/** Points in two dimensions, optionally over a scalar field such as a fitness landscape. */
public final class TracedPlane {
    private final Tracer t;
    private final String id;
    private final double xMin;
    private final double xMax;
    private final double yMin;
    private final double yMax;
    private final List<Double> xs = new ArrayList<>();
    private final List<Double> ys = new ArrayList<>();

    TracedPlane(Tracer t, String id, Json spec) {
        this.t = t;
        this.id = id;
        this.xMin = spec.get("x_min").asDouble();
        this.xMax = spec.get("x_max").asDouble();
        this.yMin = spec.get("y_min").asDouble();
        this.yMax = spec.get("y_max").asDouble();
        t.emit("plane.new", "id", id, "x_min", xMin, "x_max", xMax, "y_min", yMin, "y_max", yMax,
                "x_label", label(spec, "x_label"), "y_label", label(spec, "y_label"));
    }

    private static String label(Json spec, String name) {
        return spec.has(name) ? spec.get(name).asString() : null;
    }

    public double xMin() {
        return xMin;
    }

    public double xMax() {
        return xMax;
    }

    public double yMin() {
        return yMin;
    }

    public double yMax() {
        return yMax;
    }

    /** Show the function f(x, y) over the plane, sampled on a cols-by-rows lattice. */
    public void setField(int cols, int rows, DoubleBinaryOperator f, boolean relief) {
        double[] values = new double[cols * rows];
        for (int r = 0; r < rows; r++) {
            double y = yMin + (yMax - yMin) * r / (rows - 1);
            for (int c = 0; c < cols; c++) {
                double x = xMin + (xMax - xMin) * c / (cols - 1);
                values[r * cols + c] = f.applyAsDouble(x, y);
            }
        }
        t.emit("plane.field", "id", id, "cols", cols, "rows", rows, "values", values, "relief", relief);
    }

    /**
     * As setField, with colours (and heights) on the fixed scale lo..hi, so they mean the same in
     * every field drawn, instead of being fitted to each field's own smallest and largest values.
     */
    public void setField(int cols, int rows, DoubleBinaryOperator f, boolean relief, double lo, double hi) {
        double[] values = new double[cols * rows];
        for (int r = 0; r < rows; r++) {
            double y = yMin + (yMax - yMin) * r / (rows - 1);
            for (int c = 0; c < cols; c++) {
                double x = xMin + (xMax - xMin) * c / (cols - 1);
                values[r * cols + c] = f.applyAsDouble(x, y);
            }
        }
        t.emit("plane.field", "id", id, "cols", cols, "rows", rows, "values", values, "relief", relief, "lo", lo, "hi", hi);
    }

    /** Add a point and return its number. */
    public int add(double x, double y) {
        return add(x, y, null, "dot");
    }

    /** Add a point with a label (or null) and a shape: "dot" or "diamond". */
    public int add(double x, double y, String label, String shape) {
        xs.add(x);
        ys.add(y);
        int point = xs.size() - 1;
        t.emit("plane.add", "id", id, "point", point, "x", x, "y", y, "label", label, "shape", shape);
        return point;
    }

    public double x(int point) {
        return xs.get(point);
    }

    public double y(int point) {
        return ys.get(point);
    }

    public void move(int point, double x, double y) {
        xs.set(point, x);
        ys.set(point, y);
        t.emit("plane.move", "id", id, "point", point, "x", x, "y", y);
    }

    public void remove(int point) {
        t.emit("plane.remove", "id", id, "points", List.of(point));
    }

    /** Remove several points in one step. */
    public void removeAll(List<Integer> points) {
        t.emit("plane.remove", "id", id, "points", List.copyOf(points));
    }

    public void mark(int point, String state) {
        t.emit("plane.mark", "id", id, "points", List.of(point), "state", state);
    }

    /** Give several points the same state in one step. */
    public void markAll(List<Integer> points, String state) {
        t.emit("plane.mark", "id", id, "points", List.copyOf(points), "state", state);
    }

    /** Put the point in a numbered group, or in none with null. */
    public void group(int point, Integer group) {
        t.emit("plane.group", "id", id, "point", point, "group", group);
    }

    /** Record that the function being optimised was evaluated at the point. */
    public void probe(int point) {
        t.emit("plane.probe", "id", id, "point", point);
    }

    /** Record that two points are being compared, measured or combined. */
    public void pair(int a, int b) {
        t.emit("plane.pair", "id", id, "a", a, "b", b);
    }

    /** Draw a named line through the {x, y} positions, replacing any earlier one of that name. */
    public void path(String name, List<double[]> points, boolean closed, String state) {
        List<double[]> positions = new ArrayList<>();
        for (double[] p : points) {
            positions.add(new double[] {p[0], p[1]});
        }
        t.emit("plane.path", "id", id, "name", name, "points", positions, "closed", closed, "state", state);
    }

    /** As path; with fill true the region it encloses is shaded in its colour, and the path is closed. */
    public void path(String name, List<double[]> points, boolean closed, String state, boolean fill) {
        if (!fill) {
            path(name, points, closed, state);
            return;
        }
        List<double[]> positions = new ArrayList<>();
        for (double[] p : points) {
            positions.add(new double[] {p[0], p[1]});
        }
        t.emit("plane.path", "id", id, "name", name, "points", positions, "closed", true, "state", state, "fill", true);
    }

    /** Add one more position to the end of a named line. */
    public void extend(String name, double x, double y) {
        t.emit("plane.extend", "id", id, "name", name, "x", x, "y", y);
    }
}

// Simplex method: walk from corner to corner of the feasible region, each step improving the objective, until no neighbour is better.
package topics.optimization;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * The tableau of a problem "maximise c·(x, y) subject to A·(x, y) &lt;= b, x &gt;= 0, y &gt;= 0", with b &gt;= 0.
 *
 * <p>One row per constraint and a last row for the objective, z; one column each for x and y,
 * one slack column per constraint, and the right-hand side. Starting with every slack basic
 * puts the walk at the corner (0, 0).
 */
public final class SimplexMethod {
    private static final double EPSILON = 1e-9; // entries closer to zero than this count as zero
    private static final String[] NAMES = {"x", "y"};

    private final TracedGrid tableau;
    private final Tracer t;
    private final int m;
    private final int rhs; // the column of the right-hand side
    private final int[] basis; // which variable each row solves for: slack r to begin with

    public SimplexMethod(TracedGrid tableau, Tracer t, List<double[]> constraints, double[] objective) {
        this.tableau = tableau;
        this.t = t;
        this.m = constraints.size();
        this.rhs = m + 2;
        this.basis = new int[m];
        for (int r = 0; r < m; r++) {
            basis[r] = 2 + r;
        }
        for (int r = 0; r < m; r++) {
            for (int c = 0; c <= rhs; c++) {
                double value = 0.0;
                if (c < 2) {
                    value = constraints.get(r)[c];
                } else if (c == 2 + r) {
                    value = 1.0;
                } else if (c == rhs) {
                    value = constraints.get(r)[2];
                }
                tableau.setReal(r, c, value);
            }
        }
        // The objective row holds z - c·(x, y) = 0: a negative entry is a variable worth increasing.
        for (int c = 0; c <= rhs; c++) {
            tableau.setReal(m, c, c < 2 ? 0.0 - objective[c] : 0.0);
        }
    }

    public static String variable(int c) {
        return c < 2 ? NAMES[c] : "s" + (c - 1);
    }

    private String basisNames() {
        List<String> names = new ArrayList<>();
        for (int c : basis) {
            names.add(variable(c));
        }
        return String.join(", ", names);
    }

    /** Where the walk is: each basic variable equals its row's right-hand side, the others are 0. */
    private double[] corner() {
        double[] at = {0.0, 0.0};
        for (int r = 0; r < m; r++) {
            if (basis[r] < 2) {
                at[basis[r]] = tableau.realValue(r, rhs);
            }
        }
        return at;
    }

    /** The column with the most negative entry in the objective row (Dantzig's rule), or -1 if none is negative. */
    private int entering() {
        int best = -1;
        double lowest = -EPSILON;
        for (int c = 0; c < rhs; c++) {
            double value = tableau.getReal(m, c);
            if (value < lowest) {
                best = c;
                lowest = value;
            }
        }
        return best;
    }

    /**
     * The ratio test: the row that limits how far the entering variable can grow, or -1 if nothing does.
     *
     * <p>Only rows with a positive entry in the column limit it; the limit is rhs / entry. Of
     * equal limits the upper row wins.
     */
    private int leaving(int column) {
        int best = -1;
        double smallest = 0.0;
        for (int r = 0; r < m; r++) {
            double entry = tableau.getReal(r, column);
            if (entry > EPSILON) {
                double ratio = tableau.getReal(r, rhs) / entry;
                t.set("ratio", ratio);
                if (best < 0 || ratio < smallest) {
                    best = r;
                    smallest = ratio;
                }
            }
        }
        return best;
    }

    /** Make {@code column} basic in {@code row}: scale the row so the pivot is 1, then clear the column from every other row. */
    private void pivot(int row, int column) {
        tableau.mark(row, column, "pivot");
        double p = tableau.realValue(row, column);
        for (int c = 0; c <= rhs; c++) {
            tableau.setReal(row, c, tableau.realValue(row, c) / p);
        }
        for (int r = 0; r <= m; r++) {
            double factor = tableau.realValue(r, column);
            if (r == row || factor == 0.0) {
                continue;
            }
            for (int c = 0; c <= rhs; c++) {
                tableau.setReal(r, c, tableau.realValue(r, c) - factor * tableau.realValue(row, c));
            }
        }
        tableau.mark(row, column, "idle");
        basis[row] = column;
        t.set("basis", basisNames());
    }

    /** The number to two decimal places without trailing zeros, written the same way in every language. */
    public static String decimal(double value) {
        long hundredths = (long) Math.floor(Math.abs(value) * 100.0 + 0.5);
        String text = Long.toString(hundredths / 100);
        if (hundredths % 100 != 0) {
            text += "." + (hundredths % 100 / 10);
            if (hundredths % 10 != 0) {
                text += hundredths % 10;
            }
        }
        return value < 0.0 && hundredths > 0 ? "-" + text : text;
    }

    /** A constraint as text, such as "x + 2y &lt;= 8". */
    public static String describe(double a, double b, double rhs) {
        String text = "";
        double[] coefficients = {a, b};
        for (int k = 0; k < 2; k++) {
            double coefficient = coefficients[k];
            if (coefficient == 0.0) {
                continue;
            }
            if (!text.isEmpty()) {
                text += coefficient < 0.0 ? " - " : " + ";
            } else if (coefficient < 0.0) {
                text += "-";
            }
            if (Math.abs(coefficient) != 1.0) {
                text += decimal(Math.abs(coefficient));
            }
            text += NAMES[k];
        }
        return text + " <= " + decimal(rhs);
    }

    /** Two points on the line a·x + b·y = rhs, on opposite edges of the plane. */
    private static List<double[]> line(TracedPlane plane, double a, double b, double rhs) {
        if (Math.abs(b) >= Math.abs(a)) {
            return List.of(
                    new double[] {plane.xMin(), (rhs - a * plane.xMin()) / b},
                    new double[] {plane.xMax(), (rhs - a * plane.xMax()) / b});
        }
        return List.of(
                new double[] {(rhs - b * plane.yMin()) / a, plane.yMin()},
                new double[] {(rhs - b * plane.yMax()) / a, plane.yMax()});
    }

    /** The part of a convex polygon where a·x + b·y &lt;= rhs (one step of Sutherland-Hodgman clipping). */
    private static List<double[]> clip(List<double[]> polygon, double a, double b, double rhs) {
        List<double[]> kept = new ArrayList<>();
        for (int k = 0; k < polygon.size(); k++) {
            double px = polygon.get(k)[0];
            double py = polygon.get(k)[1];
            double qx = polygon.get((k + 1) % polygon.size())[0];
            double qy = polygon.get((k + 1) % polygon.size())[1];
            double pOver = a * px + b * py - rhs; // how far each end is past the line; <= 0 is inside
            double qOver = a * qx + b * qy - rhs;
            if (pOver <= 0.0) {
                kept.add(new double[] {px, py});
            }
            if ((pOver <= 0.0) != (qOver <= 0.0)) {
                // Where the edge from p to q crosses the line.
                // One end is inside and one is not, so pOver - qOver is never 0.
                double share = pOver / (pOver - qOver);
                kept.add(new double[] {px + share * (qx - px), py + share * (qy - py)});
            }
        }
        return kept;
    }

    public static void run(Json input, Tracer t) {
        List<double[]> constraints = new ArrayList<>();
        for (Json row : input.get("constraints").asList()) {
            constraints.add(new double[] {row.get(0).asDouble(), row.get(1).asDouble(), row.get(2).asDouble()});
        }
        Json goal = input.get("objective");
        double[] objective = {goal.get(0).asDouble(), goal.get(1).asDouble()};
        int m = constraints.size();
        TracedPlane plane = t.plane("feasible region", input.get("plane"));

        // The feasible region: the plane's rectangle cut down by x >= 0, y >= 0 and every constraint.
        List<double[]> region = List.of(
                new double[] {plane.xMin(), plane.yMin()},
                new double[] {plane.xMax(), plane.yMin()},
                new double[] {plane.xMax(), plane.yMax()},
                new double[] {plane.xMin(), plane.yMax()});
        region = clip(region, -1.0, 0.0, 0.0);
        region = clip(region, 0.0, -1.0, 0.0);
        for (double[] constraint : constraints) {
            region = clip(region, constraint[0], constraint[1], constraint[2]);
            plane.path(describe(constraint[0], constraint[1], constraint[2]), line(plane, constraint[0], constraint[1], constraint[2]), false, null);
        }
        plane.path("feasible region", region, true, "done");

        List<String> rows = new ArrayList<>();
        List<String> columns = new ArrayList<>(List.of(NAMES));
        for (int r = 0; r < m; r++) {
            rows.add("row " + (r + 1));
            columns.add("s" + (r + 1));
        }
        rows.add("z");
        columns.add("rhs");
        TracedGrid tableau = t.table("tableau", rows, columns);
        SimplexMethod simplex = new SimplexMethod(tableau, t, constraints, objective);
        t.set("basis", simplex.basisNames());
        int corner = plane.add(0.0, 0.0, "corner", "diamond");
        plane.path("route", List.<double[]>of(new double[] {0.0, 0.0}), false, "path");
        // Every point of this line has the same objective value as the corner: the walk pushes it outwards.
        plane.path("objective", line(plane, objective[0], objective[1], 0.0), false, "frontier");
        t.set("z", 0.0);

        int maxPivots = input.get("max_pivots").asInt();
        for (int pivots = 0; pivots <= maxPivots; pivots++) {
            int column = simplex.entering();
            if (column < 0) {
                t.note("No entry of the objective row is negative: no neighbouring corner is better, so this one is optimal");
                plane.mark(corner, "done");
                return;
            }
            if (pivots == maxPivots) {
                t.note("Stopped at the limit of " + pivots + " pivots");
                return;
            }
            t.set("entering", variable(column));
            int row = simplex.leaving(column);
            t.set("ratio", null);
            if (row < 0) {
                // Nothing limits the entering variable: increase it for ever along this edge.
                double[] at = simplex.corner();
                double dx = column == 0 ? 1.0 : 0.0;
                double dy = column == 1 ? 1.0 : 0.0;
                for (int r = 0; r < m; r++) {
                    if (simplex.basis[r] < 2) {
                        double change = -tableau.realValue(r, column);
                        if (simplex.basis[r] == 0) {
                            dx = change;
                        } else {
                            dy = change;
                        }
                    }
                }
                double reach = (plane.xMax() - plane.xMin()) + (plane.yMax() - plane.yMin());
                plane.path("unbounded edge", List.of(at, new double[] {at[0] + dx * reach, at[1] + dy * reach}), false, "rejected");
                plane.mark(corner, "rejected");
                t.note("No row limits " + variable(column) + ": the objective grows without bound along this edge");
                return;
            }
            t.set("leaving", variable(simplex.basis[row]));
            simplex.pivot(row, column);
            double[] at = simplex.corner();
            plane.move(corner, at[0], at[1]);
            plane.extend("route", at[0], at[1]);
            double z = tableau.realValue(m, simplex.rhs);
            plane.path("objective", line(plane, objective[0], objective[1], z), false, "frontier");
            t.set("z", z);
        }
    }
}

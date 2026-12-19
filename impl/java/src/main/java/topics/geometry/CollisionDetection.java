// Collision detection between two convex polygons: a quick test on their bounding boxes, then the separating
// axis theorem (SAT) and the Gilbert-Johnson-Keerthi algorithm (GJK).
//
// Two convex shapes are apart exactly when some line separates them, and then one such line is parallel to an
// edge of one of them. SAT projects both polygons onto the normal of every edge: a gap on any axis proves they
// are apart, and if every axis overlaps, the smallest overlap gives the shortest push that separates them.
// GJK asks the same question of the Minkowski difference A - B, the set of all a - b: the shapes meet exactly
// when it contains the origin. It builds a triangle of points of A - B, each found by a support query (the
// point furthest in a direction), always heading towards the origin, until the triangle holds the origin or
// a support point fails to get past it.
package topics.geometry;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;

public final class CollisionDetection {
    private CollisionDetection() {}

    private static final int MAX_STEPS = 32; // GJK never needs this many steps on the shapes here

    /** Newton's method from above: each step lands nearer the root, until it stops getting smaller. */
    public static double squareRoot(double x) {
        if (x <= 0.0) {
            return 0.0;
        }
        double r = x > 1.0 ? x : 1.0;
        while (true) {
            double next = 0.5 * (r + x / r);
            if (next >= r) {
                return r;
            }
            r = next;
        }
    }

    private static double dot(double[] a, double[] b) {
        return a[0] * b[0] + a[1] * b[1];
    }

    private static double cross(double[] a, double[] b) {
        return a[0] * b[1] - a[1] * b[0];
    }

    private static double[] pt(double x, double y) {
        return new double[] {x, y};
    }

    /** The number to two decimal places, written the same way in every language. */
    private static String decimal(double value) {
        int hundredths = (int) (Math.abs(value) * 100.0 + 0.5);
        String text = (hundredths / 100) + "." + (hundredths % 100 / 10) + (hundredths % 10);
        return value < 0.0 && hundredths > 0 ? "-" + text : text;
    }

    /** The axis-aligned bounding box: least x, least y, greatest x, greatest y. */
    private static double[] box(List<double[]> poly) {
        double[] out = {poly.get(0)[0], poly.get(0)[1], poly.get(0)[0], poly.get(0)[1]};
        for (double[] p : poly) {
            out[0] = Math.min(out[0], p[0]);
            out[1] = Math.min(out[1], p[1]);
            out[2] = Math.max(out[2], p[0]);
            out[3] = Math.max(out[3], p[1]);
        }
        return out;
    }

    /** The interval the polygon covers along the axis, in units of the axis's length squared. */
    private static double[] projection(List<double[]> poly, double[] axis) {
        double lo = dot(poly.get(0), axis);
        double hi = lo;
        for (int k = 1; k < poly.size(); k++) {
            double d = dot(poly.get(k), axis);
            lo = Math.min(lo, d);
            hi = Math.max(hi, d);
        }
        return new double[] {lo, hi};
    }

    /**
     * Project both polygons onto every edge normal. Returns null on finding a gap, or else the shortest vector
     * that pushes B out of A (zero length when they only touch).
     */
    public static double[] sat(List<double[]> a, List<double[]> b, TracedPlane shapes, TracedGrid axes, double reach,
            Tracer t) {
        double[] best = null;
        int bestRow = -1;
        double least = 0.0; // the shortest push found so far
        String[] owners = {"A", "B"};
        for (int o = 0; o < 2; o++) {
            String owner = owners[o];
            List<double[]> poly = o == 0 ? a : b;
            for (int i = 0; i < poly.size(); i++) {
                double[] p = poly.get(i);
                double[] q = poly.get((i + 1) % poly.size());
                double[] axis = {q[1] - p[1], p[0] - q[0]}; // the outward normal of edge p -> q
                double length2 = dot(axis, axis);
                double unit = squareRoot(length2);
                double[] pa = projection(a, axis);
                double[] pb = projection(b, axis);
                double aLo = pa[0];
                double aHi = pa[1];
                double bLo = pb[0];
                double bHi = pb[1];
                // Distances along the axis are the projections divided by the axis's length.
                int row = axes.addRow(owner + (i + 1));
                axes.setReal(row, 0, aLo / unit);
                axes.setReal(row, 1, aHi / unit);
                axes.setReal(row, 2, bLo / unit);
                axes.setReal(row, 3, bHi / unit);
                // The axis through the origin, across the plane, with each projection drawn along it.
                double stretch = reach / unit;
                shapes.path("axis", List.of(pt(-axis[0] * stretch, -axis[1] * stretch), pt(axis[0] * stretch, axis[1] * stretch)),
                        false, null);
                shapes.path("A on axis", List.of(pt(axis[0] * aLo / length2, axis[1] * aLo / length2),
                        pt(axis[0] * aHi / length2, axis[1] * aHi / length2)), false, "frontier");
                shapes.path("B on axis", List.of(pt(axis[0] * bLo / length2, axis[1] * bLo / length2),
                        pt(axis[0] * bHi / length2, axis[1] * bHi / length2)), false, "tree");
                // B can leave by moving along the axis either way; the shorter way is the overlap.
                double forward = aHi - bLo;
                double backward = bHi - aLo;
                double overlap = Math.min(forward, backward);
                if (overlap < 0.0) {
                    axes.setText(row, 4, "gap");
                    axes.mark(row, 4, "rejected");
                    t.note("Axis " + owner + (i + 1) + " shows a gap: a line along edge " + owner + (i + 1)
                            + " separates the shapes");
                    return null;
                }
                double depth = overlap / unit;
                axes.setReal(row, 4, depth);
                if (best == null || depth < least) {
                    if (bestRow >= 0) {
                        axes.mark(bestRow, 4, "idle");
                    }
                    least = depth;
                    bestRow = row;
                    axes.mark(row, 4, "path");
                    double sign = forward <= backward ? 1.0 : -1.0;
                    best = pt(sign * axis[0] * overlap / length2, sign * axis[1] * overlap / length2);
                }
            }
        }
        shapes.path("axis", List.of(), false, null);
        shapes.path("A on axis", List.of(), false, null);
        shapes.path("B on axis", List.of(), false, null);
        return best;
    }

    /** The vertex furthest in direction d; ties go to the earlier vertex. */
    private static double[] support(List<double[]> poly, double[] d) {
        double[] best = poly.get(0);
        for (int k = 1; k < poly.size(); k++) {
            if (dot(poly.get(k), d) > dot(best, d)) {
                best = poly.get(k);
            }
        }
        return best;
    }

    private static double[] minkowski(List<double[]> a, List<double[]> b, double[] d) {
        double[] p = support(a, d);
        double[] q = support(b, pt(-d[0], -d[1]));
        return pt(p[0] - q[0], p[1] - q[1]);
    }

    private static String whole(double x) {
        return x >= 0.0 ? String.valueOf((int) x) : "-" + (int) -x;
    }

    private static String pointText(double[] p) {
        return "(" + whole(p[0]) + ", " + whole(p[1]) + ")";
    }

    /** Whether the closed polygons meet: does A - B contain the origin? Null if it gives up after MAX_STEPS. */
    public static Boolean gjk(List<double[]> a, List<double[]> b, TracedPlane diff, Tracer t) {
        double[] d = pt(1.0, 0.0);
        List<double[]> simplex = new ArrayList<>();
        simplex.add(minkowski(a, b, d));
        diff.path("simplex", simplex, false, "active");
        if (simplex.get(0)[0] == 0.0 && simplex.get(0)[1] == 0.0) {
            return true;
        }
        d = pt(-simplex.get(0)[0], -simplex.get(0)[1]);
        for (int step = 0; step < MAX_STEPS; step++) {
            double[] last = simplex.get(simplex.size() - 1);
            diff.path("direction", List.of(last, pt(last[0] + d[0] * 0.5, last[1] + d[1] * 0.5)), false, "frontier");
            double[] p = minkowski(a, b, d);
            t.set("support", pointText(p));
            if (dot(p, d) < 0.0) {
                diff.path("direction", List.of(), false, null);
                t.note("The furthest point of A - B in that direction stops short of the origin: the shapes are apart");
                return false;
            }
            simplex.add(p);
            diff.path("simplex", simplex, simplex.size() == 3, "active");
            if (simplex.size() == 2) {
                double[] q = simplex.get(0);
                double[] newest = simplex.get(1);
                double[] edge = pt(q[0] - newest[0], q[1] - newest[1]);
                double[] toOrigin = pt(-newest[0], -newest[1]);
                double turn = cross(edge, toOrigin);
                if (turn == 0.0) { // the origin is on the line through the two points, and between them
                    diff.path("direction", List.of(), false, null);
                    t.note("The origin lies on the segment between the two points: A - B reaches it, so the shapes meet");
                    return true;
                }
                d = turn > 0.0 ? pt(-edge[1], edge[0]) : pt(edge[1], -edge[0]);
            } else {
                double[] c = simplex.get(0);
                double[] q = simplex.get(1);
                double[] newest = simplex.get(2);
                double[] toOrigin = pt(-newest[0], -newest[1]);
                double[] ab = pt(q[0] - newest[0], q[1] - newest[1]);
                double[] ac = pt(c[0] - newest[0], c[1] - newest[1]);
                double[] abOut = cross(ab, ac) < 0.0 ? pt(-ab[1], ab[0]) : pt(ab[1], -ab[0]); // away from c
                double[] acOut = cross(ac, ab) < 0.0 ? pt(-ac[1], ac[0]) : pt(ac[1], -ac[0]); // away from q
                if (dot(abOut, toOrigin) > 0.0) {
                    simplex = new ArrayList<>(List.of(q, newest));
                    d = abOut;
                } else if (dot(acOut, toOrigin) > 0.0) {
                    simplex = new ArrayList<>(List.of(c, newest));
                    d = acOut;
                } else {
                    diff.path("direction", List.of(), false, null);
                    t.note("The triangle holds the origin: A - B contains it, so the shapes meet");
                    return true;
                }
                diff.path("simplex", simplex, false, "active");
            }
        }
        return null;
    }

    private static boolean turnsLeft(List<double[]> chain, double[] p) {
        double[] a = chain.get(chain.size() - 2);
        double[] b = chain.get(chain.size() - 1);
        return cross(pt(b[0] - a[0], b[1] - a[1]), pt(p[0] - a[0], p[1] - a[1])) > 0.0;
    }

    /** The convex hull, counterclockwise (Andrew's monotone chain). */
    public static List<double[]> hull(List<double[]> points) {
        List<double[]> sorted = new ArrayList<>(points);
        sorted.sort(Comparator.<double[]>comparingDouble(p -> p[0]).thenComparingDouble(p -> p[1]));
        List<double[]> pts = new ArrayList<>();
        for (double[] p : sorted) {
            if (pts.isEmpty() || pts.get(pts.size() - 1)[0] != p[0] || pts.get(pts.size() - 1)[1] != p[1]) {
                pts.add(p);
            }
        }
        if (pts.size() < 3) {
            return pts;
        }
        List<double[]> lower = new ArrayList<>();
        for (double[] p : pts) {
            while (lower.size() >= 2 && !turnsLeft(lower, p)) {
                lower.remove(lower.size() - 1);
            }
            lower.add(p);
        }
        List<double[]> upper = new ArrayList<>();
        for (int k = pts.size() - 1; k >= 0; k--) {
            while (upper.size() >= 2 && !turnsLeft(upper, pts.get(k))) {
                upper.remove(upper.size() - 1);
            }
            upper.add(pts.get(k));
        }
        List<double[]> out = new ArrayList<>(lower.subList(0, lower.size() - 1));
        out.addAll(upper.subList(0, upper.size() - 1));
        return out;
    }

    /** A square view around the points and the origin, with a margin. */
    private static double[] bounds(List<double[]> points) {
        double lo = 0.0;
        double hi = 0.0;
        for (double[] p : points) {
            lo = Math.min(lo, Math.min(p[0], p[1]));
            hi = Math.max(hi, Math.max(p[0], p[1]));
        }
        return new double[] {lo - 2.0, hi + 2.0};
    }

    private static Json square(double[] range) {
        return Json.parse("{\"x_min\":" + range[0] + ",\"x_max\":" + range[1] + ",\"y_min\":" + range[0]
                + ",\"y_max\":" + range[1] + "}");
    }

    private static List<double[]> read(Json list) {
        List<double[]> out = new ArrayList<>();
        for (Json p : list.asList()) {
            out.add(pt(p.get(0).asDouble(), p.get(1).asDouble()));
        }
        return out;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "A");
        t.legend("tree", "B");
        t.legend("active", "Simplex");
        t.legend("path", "Push-out");
        List<double[]> a = read(input.get("a"));
        List<double[]> b = read(input.get("b"));
        List<double[]> both = new ArrayList<>(a);
        both.addAll(b);
        double[] range = bounds(both);
        TracedPlane shapes = t.plane("shapes", square(range));
        shapes.path("A", a, true, "frontier", true);
        shapes.path("B", b, true, "tree", true);

        // Broad phase: boxes are cheap to compare, and boxes that miss each other prove the shapes miss.
        double[] ba = box(a);
        double[] bb = box(b);
        shapes.path("box A", List.of(pt(ba[0], ba[1]), pt(ba[2], ba[1]), pt(ba[2], ba[3]), pt(ba[0], ba[3])), true, "frontier");
        shapes.path("box B", List.of(pt(bb[0], bb[1]), pt(bb[2], bb[1]), pt(bb[2], bb[3]), pt(bb[0], bb[3])), true, "tree");
        if (ba[2] < bb[0] || bb[2] < ba[0] || ba[3] < bb[1] || bb[3] < ba[1]) {
            t.note("The bounding boxes do not overlap: the shapes cannot touch, and no closer test is needed");
            return;
        }
        t.note("The bounding boxes overlap, so look closer");

        TracedGrid axes = t.table("axes", List.of(), List.of("A from", "A to", "B from", "B to", "overlap"));
        double[] push = sat(a, b, shapes, axes, range[1] - range[0], t);
        if (push != null) {
            double length2 = dot(push, push);
            if (length2 == 0.0) {
                t.note("Every axis overlaps, the least by nothing: the shapes touch");
            } else {
                List<double[]> moved = new ArrayList<>();
                for (double[] p : b) {
                    moved.add(pt(p[0] + push[0], p[1] + push[1]));
                }
                shapes.path("push-out", List.of(pt(0.0, 0.0), push), false, "path");
                shapes.path("B pushed out", moved, true, "path");
                t.note("Every axis overlaps: they collide. Pushing B by (" + decimal(push[0]) + ", " + decimal(push[1])
                        + "), " + decimal(squareRoot(length2)) + " long, separates them");
            }
        }

        List<double[]> all = new ArrayList<>();
        for (double[] p : a) {
            for (double[] q : b) {
                all.add(pt(p[0] - q[0], p[1] - q[1]));
            }
        }
        List<double[]> differences = hull(all);
        TracedPlane diff = t.plane("A - B", square(bounds(differences)));
        diff.path("A - B", differences, true, "visited", true);
        int origin = diff.add(0.0, 0.0, "origin", "diamond");
        diff.mark(origin, "target");
        t.note("GJK: does A - B contain the origin?");
        Boolean met = gjk(a, b, diff, t);
        t.set("GJK", met == null ? "no answer" : met ? "meet" : "apart");
    }
}

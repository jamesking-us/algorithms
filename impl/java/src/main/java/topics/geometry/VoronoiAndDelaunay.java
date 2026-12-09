// Delaunay triangulation by Bowyer-Watson, then the Voronoi diagram as its dual.
//
// The tests that decide anything are exact: coordinates are whole numbers and the in-circle
// test is an integer determinant. Circumcentres are fractions, and are turned into floating
// point only to be drawn.
package topics.geometry;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

/**
 * Triangles are arrays {a, b, c} of vertex numbers in counter-clockwise order. Vertices 0 .. n-1 are
 * the points; n, n+1 and n+2 are the corners of the super-triangle.
 */
public final class VoronoiAndDelaunay {
    // A triangle far larger than the picture that holds every point (0..60): its corners lie
    // far outside the plane, so the edges that reach them leave the picture.
    private static final long[][] SUPER = {{-9973, -10007}, {10039, -9967}, {31, 10009}};
    private static final int STEPS = 48; // corners of the polygon drawn for a circle
    private static final double TURN = 6.283185307179586 / STEPS;

    private final Tracer t;
    private final TracedPlane plane;
    private final int n;
    private final List<Long> xs;
    private final List<Long> ys;
    private List<int[]> triangles = new ArrayList<>();
    private final Set<List<Integer>> drawn = new HashSet<>(); // the edges on screen
    private final List<int[]> fan = new ArrayList<>(); // the edges made by the last insertion
    private int tests;

    public VoronoiAndDelaunay(Tracer t, TracedPlane plane, List<Long> xs, List<Long> ys) {
        this.t = t;
        this.plane = plane;
        this.n = xs.size();
        this.xs = new ArrayList<>(xs);
        this.ys = new ArrayList<>(ys);
        for (long[] corner : SUPER) {
            this.xs.add(corner[0]);
            this.ys.add(corner[1]);
        }
    }

    /** Point names: A, B, ..., Z, then A1, B1, ... */
    public static String name(int i) {
        String letter = String.valueOf((char) ('A' + i % 26));
        return i < 26 ? letter : letter + (i / 26);
    }

    /**
     * Positive when d is inside the circle through a, b, c (counter-clockwise), negative outside. The
     * 3-by-3 determinant of the rows (x - dx, y - dy, (x - dx)^2 + (y - dy)^2).
     */
    public static long inCircle(long ax, long ay, long bx, long by, long cx, long cy, long dx, long dy) {
        long adx = ax - dx;
        long ady = ay - dy;
        long bdx = bx - dx;
        long bdy = by - dy;
        long cdx = cx - dx;
        long cdy = cy - dy;
        long ad = adx * adx + ady * ady;
        long bd = bdx * bdx + bdy * bdy;
        long cd = cdx * cdx + cdy * cdy;
        return adx * (bdy * cd - cdy * bd) - ady * (bdx * cd - cdx * bd) + ad * (bdx * cdy - cdx * bdy);
    }

    /** The centre of the circle through a, b and c: two exact fractions, one division each. */
    public static double[] circumcentre(long ax, long ay, long bx, long by, long cx, long cy) {
        long d = 2 * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by));
        long a2 = ax * ax + ay * ay;
        long b2 = bx * bx + by * by;
        long c2 = cx * cx + cy * cy;
        long ux = a2 * (by - cy) + b2 * (cy - ay) + c2 * (ay - by);
        long uy = a2 * (cx - bx) + b2 * (ax - cx) + c2 * (bx - ax);
        return new double[] {(double) ux / (double) d, (double) uy / (double) d};
    }

    /** A circle around (cx, cy) through (px, py), as a polygon: no square root is needed. */
    private static List<double[]> circle(double cx, double cy, double px, double py) {
        double dx = px - cx;
        double dy = py - cy;
        List<double[]> corners = new ArrayList<>();
        for (int k = 0; k < STEPS; k++) {
            double c = Fmath.cos(k * TURN);
            double s = Fmath.sin(k * TURN);
            corners.add(new double[] {cx + (dx * c - dy * s), cy + (dx * s + dy * c)});
        }
        return corners;
    }

    /** Does the triangle have the directed edge u -> v? */
    private static boolean hasEdge(int[] triangle, int u, int v) {
        for (int k = 0; k < 3; k++) {
            if (triangle[k] == u && triangle[(k + 1) % 3] == v) {
                return true;
            }
        }
        return false;
    }

    private long x(int v) {
        return xs.get(v);
    }

    private long y(int v) {
        return ys.get(v);
    }

    private boolean isSuper(int v) {
        return v >= n;
    }

    private boolean usesSuper(int[] tri) {
        return isSuper(tri[0]) || isSuper(tri[1]) || isSuper(tri[2]);
    }

    // -- drawing edges -------------------------------------------------------------

    private void drawEdge(int u, int v, String state) {
        int a = Math.min(u, v);
        int b = Math.max(u, v);
        if (isSuper(a)) {
            return; // both ends are far outside the picture
        }
        drawn.add(List.of(a, b));
        plane.path("edge " + a + " " + b, List.of(new double[] {x(a), y(a)}, new double[] {x(b), y(b)}), false, state);
    }

    private void eraseEdge(int u, int v) {
        int a = Math.min(u, v);
        int b = Math.max(u, v);
        if (drawn.remove(List.of(a, b))) {
            plane.path("edge " + a + " " + b, List.of(), false, null);
        }
    }

    // -- Bowyer-Watson -------------------------------------------------------------

    public List<int[]> triangulate() {
        triangles.add(new int[] {n, n + 1, n + 2});
        t.note("Start with one huge triangle around every point; its corners are far outside the picture");
        for (int p = 0; p < n; p++) {
            insert(p);
        }
        removeSuper();
        return triangles;
    }

    /** Is point p strictly inside the circle through the triangle's corners? */
    private boolean contains(int[] tri, int p) {
        return inCircle(x(tri[0]), y(tri[0]), x(tri[1]), y(tri[1]), x(tri[2]), y(tri[2]), x(p), y(p)) > 0;
    }

    /** Remove every triangle whose circle holds p, then join p to the edge of the hole. */
    private void insert(int p) {
        for (int[] edge : fan) {
            drawEdge(edge[0], edge[1], null);
        }
        fan.clear();
        plane.mark(p, "active");

        List<int[]> bad = new ArrayList<>();
        List<int[]> kept = new ArrayList<>();
        for (int[] triangle : triangles) {
            tests++;
            if (contains(triangle, p)) {
                bad.add(triangle);
            } else {
                kept.add(triangle);
            }
        }
        t.set("in-circle tests", tests);
        t.set("cavity triangles", bad.size());
        int circles = 0;
        for (int[] tri : bad) {
            if (!usesSuper(tri)) {
                double[] centre = circumcentre(x(tri[0]), y(tri[0]), x(tri[1]), y(tri[1]), x(tri[2]), y(tri[2]));
                plane.path("circle " + circles, circle(centre[0], centre[1], x(tri[0]), y(tri[0])), true, "rejected");
                circles++;
            }
        }

        // The hole's edge: edges of bad triangles that no other bad triangle shares. A shared
        // edge is inside the hole, and goes.
        List<int[]> boundary = new ArrayList<>();
        for (int i = 0; i < bad.size(); i++) {
            for (int k = 0; k < 3; k++) {
                int u = bad.get(i)[k];
                int v = bad.get(i)[(k + 1) % 3];
                boolean shared = false;
                for (int j = 0; j < bad.size(); j++) {
                    if (j != i && hasEdge(bad.get(j), v, u)) {
                        shared = true;
                    }
                }
                if (!shared) {
                    boundary.add(new int[] {u, v});
                } else if (u < v) {
                    eraseEdge(u, v);
                }
            }
        }
        triangles = kept;
        for (int[] edge : boundary) {
            triangles.add(new int[] {edge[0], edge[1], p});
            drawEdge(p, edge[0], "active");
            fan.add(new int[] {p, edge[0]});
        }
        for (int k = 0; k < circles; k++) {
            plane.path("circle " + k, List.of(), false, null);
        }
        plane.mark(p, "visited");
        t.set("triangles", triangles.size());
    }

    /** Drop every triangle that uses a corner of the super-triangle: what is left is the triangulation. */
    private void removeSuper() {
        for (int[] edge : fan) {
            drawEdge(edge[0], edge[1], null);
        }
        fan.clear();
        t.note("Drop every triangle that uses a corner of the huge triangle");
        List<int[]> kept = new ArrayList<>();
        for (int[] triangle : triangles) {
            if (usesSuper(triangle)) {
                for (int k = 0; k < 3; k++) {
                    int u = triangle[k];
                    int v = triangle[(k + 1) % 3];
                    if (isSuper(u) || isSuper(v)) {
                        eraseEdge(u, v); // an edge between two points stays: it is on the hull
                    }
                }
            } else {
                kept.add(triangle);
            }
        }
        triangles = kept;
        t.set("triangles", triangles.size());
        List<Integer> points = new ArrayList<>();
        for (int i = 0; i < n; i++) {
            points.add(i);
        }
        plane.markAll(points, "done");
    }

    // -- Voronoi -------------------------------------------------------------------

    /**
     * Each triangle's circumcentre is a Voronoi vertex. Join the centres of triangles that share an
     * edge; an edge on the hull gets a ray outwards instead.
     */
    public void voronoi() {
        t.note("The Voronoi diagram: join the circumcentres of every two triangles that share an edge");
        List<double[]> centres = new ArrayList<>();
        for (int[] tri : triangles) {
            double[] centre = circumcentre(x(tri[0]), y(tri[0]), x(tri[1]), y(tri[1]), x(tri[2]), y(tri[2]));
            centres.add(centre);
            double cx = centre[0];
            double cy = centre[1];
            if (plane.xMin() <= cx && cx <= plane.xMax() && plane.yMin() <= cy && cy <= plane.yMax()) {
                plane.add(cx, cy, null, "diamond");
            }
        }
        int rays = 0;
        for (int i = 0; i < triangles.size(); i++) {
            int[] triangle = triangles.get(i);
            for (int k = 0; k < 3; k++) {
                int u = triangle[k];
                int v = triangle[(k + 1) % 3];
                int neighbour = -1;
                for (int j = 0; j < triangles.size(); j++) {
                    if (hasEdge(triangles.get(j), v, u)) {
                        neighbour = j;
                    }
                }
                double[] from = centres.get(i);
                if (neighbour > i) {
                    plane.path("voronoi " + i + " " + neighbour, List.of(from, centres.get(neighbour)), false, "path");
                } else if (neighbour < 0) {
                    // A hull edge: the cell boundary runs out to the right of u -> v, for ever.
                    double outX = from[0] + 100.0 * (double) (y(v) - y(u));
                    double outY = from[1] - 100.0 * (double) (x(v) - x(u));
                    plane.path("ray " + rays, List.of(from, new double[] {outX, outY}), false, "path");
                    rays++;
                }
            }
        }
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("plane", input.get("plane"));
        List<Long> xs = new ArrayList<>();
        List<Long> ys = new ArrayList<>();
        for (Json p : input.get("points").asList()) {
            xs.add(p.get(0).asLong());
            ys.add(p.get(1).asLong());
        }
        for (int i = 0; i < xs.size(); i++) {
            plane.add(xs.get(i), ys.get(i), name(i), "dot");
        }
        VoronoiAndDelaunay delaunay = new VoronoiAndDelaunay(t, plane, xs, ys);
        delaunay.triangulate();
        delaunay.voronoi();
    }
}

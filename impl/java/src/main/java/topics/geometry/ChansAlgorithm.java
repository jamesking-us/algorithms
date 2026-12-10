// Chan's algorithm: the convex hull in O(n log h) time, for h corners, by guessing h.
//
// Guess that the hull has at most m corners. Split the points into groups of m, find each group's
// hull by Graham scan, and then wrap the whole set as Jarvis march does, but over the small hulls:
// the next corner is the best of one tangent per small hull, and each tangent is found by binary
// search. If m wrapping steps do not get back to the start, the guess was too small: square it.
package topics.geometry;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ChansAlgorithm {
    private ChansAlgorithm() {}

    /** Point names: A, B, ..., Z, then A1, B1, ... */
    private static String name(int i) {
        String letter = String.valueOf((char) ('A' + i % 26));
        return i < 26 ? letter : letter + (i / 26);
    }

    /** Twice the signed area of o, a, b: positive when o -> a -> b turns left, zero when they are in line. */
    private static double cross(TracedPlane plane, int o, int a, int b) {
        double ax = plane.x(a) - plane.x(o);
        double ay = plane.y(a) - plane.y(o);
        double bx = plane.x(b) - plane.x(o);
        double by = plane.y(b) - plane.y(o);
        return ax * by - ay * bx;
    }

    private static double distance2(TracedPlane plane, int a, int b) {
        double dx = plane.x(b) - plane.x(a);
        double dy = plane.y(b) - plane.y(a);
        return dx * dx + dy * dy;
    }

    /** The lowest point, the leftmost of those if several are equally low. It is always a corner. */
    private static int lowest(TracedPlane plane, List<Integer> points) {
        int best = points.get(0);
        for (int k = 1; k < points.size(); k++) {
            int p = points.get(k);
            if (plane.y(p) < plane.y(best) || (plane.y(p) == plane.y(best) && plane.x(p) < plane.x(best))) {
                best = p;
            }
        }
        return best;
    }

    /** The corners of the hull of a few points, counter-clockwise from the lowest (see Graham scan). */
    private static List<Integer> grahamScan(TracedPlane plane, List<Integer> points) {
        int pivot = lowest(plane, points);
        List<Integer> rest = new ArrayList<>();
        for (int p : points) {
            if (p != pivot) {
                rest.add(p);
            }
        }
        rest.sort((a, b) -> {
            double turn = cross(plane, pivot, a, b);
            if (turn != 0) {
                return turn > 0 ? -1 : 1;
            }
            double near = distance2(plane, pivot, a);
            double far = distance2(plane, pivot, b);
            if (near != far) {
                return near < far ? -1 : 1;
            }
            return Integer.compare(a, b);
        });
        List<Integer> hull = new ArrayList<>();
        hull.add(pivot);
        for (int p : rest) {
            while (hull.size() >= 2 && cross(plane, hull.get(hull.size() - 2), hull.get(hull.size() - 1), p) <= 0) {
                hull.remove(hull.size() - 1);
            }
            hull.add(p);
        }
        return hull;
    }

    /** Seen from p, is a a better next corner than b? It is if b lies to its left, or in line but nearer. */
    private static boolean better(TracedPlane plane, int p, int a, int b) {
        double turn = cross(plane, p, a, b);
        return turn > 0 || (turn == 0 && distance2(plane, p, a) > distance2(plane, p, b));
    }

    private static boolean falls(TracedPlane plane, List<Integer> hull, int p, int i) {
        return better(plane, p, hull.get((i + 1) % hull.size()), hull.get(i));
    }

    /**
     * The corner q of a small hull with the whole hull to the left of p -> q, by binary search.
     *
     * <p>Walking round the hull, the corners get better (seen from p) up to the tangent and then
     * worse: a single valley. Whether a step from corner i to i+1 goes downhill, together with
     * whether i beats corner 0, says on which side of the tangent i lies.
     */
    private static int tangent(TracedPlane plane, List<Integer> hull, int p) {
        int n = hull.size();
        int at = hull.indexOf(p);
        if (at >= 0) { // p is a corner of this hull: the next corner round is the tangent
            return hull.get((at + 1) % n);
        }
        boolean startsFalling = falls(plane, hull, p, 0);
        int lo = 1; // find the first corner from 1 on that is at or past the tangent; n stands for corner 0
        int hi = n;
        while (lo < hi) {
            int mid = (lo + hi) / 2;
            plane.pair(p, hull.get(mid));
            boolean past;
            if (startsFalling) {
                past = !(falls(plane, hull, p, mid) && better(plane, p, hull.get(mid), hull.get(0)));
            } else {
                past = !falls(plane, hull, p, mid) && better(plane, p, hull.get(mid), hull.get(0));
            }
            if (past) {
                hi = mid;
            } else {
                lo = mid + 1;
            }
        }
        return hull.get(lo % n);
    }

    private static List<double[]> positions(TracedPlane plane, List<Integer> points) {
        List<double[]> out = new ArrayList<>();
        for (int p : points) {
            out.add(new double[] {plane.x(p), plane.y(p)});
        }
        return out;
    }

    /** Return the corners of the convex hull, counter-clockwise from the lowest point. */
    public static List<Integer> chansAlgorithm(TracedPlane plane, Tracer t, List<Integer> points) {
        int n = points.size();
        int start = lowest(plane, points);
        long m = 4;
        int attempt = 1;
        while (true) {
            m = Math.min(m, n);
            t.set("attempt", attempt);
            t.set("m", m);
            // Split into groups of m points, in input order, and find the hull of each group.
            List<List<Integer>> groups = new ArrayList<>();
            for (int k = 0; k < n; k += (int) m) {
                groups.add(new ArrayList<>(points.subList(k, (int) Math.min(k + m, n))));
            }
            List<List<Integer>> hulls = new ArrayList<>();
            plane.markAll(points, "idle");
            for (int g = 0; g < groups.size(); g++) {
                List<Integer> group = groups.get(g);
                for (int p : group) {
                    plane.group(p, g);
                }
                List<Integer> hull = grahamScan(plane, group);
                hulls.add(hull);
                plane.path("group " + g, positions(plane, hull), true, null);
                List<Integer> inside = new ArrayList<>();
                for (int p : group) {
                    if (!hull.contains(p)) {
                        inside.add(p);
                    }
                }
                if (!inside.isEmpty()) {
                    plane.markAll(inside, "rejected");
                }
            }

            // Wrap: at most m steps, each taking the best of one tangent per small hull.
            List<Integer> wrap = new ArrayList<>();
            wrap.add(start);
            plane.mark(start, "path");
            plane.path("wrap", positions(plane, List.of(start)), false, "active");
            for (long step = 0; step < m; step++) {
                int here = wrap.get(wrap.size() - 1);
                List<Integer> candidates = new ArrayList<>();
                for (List<Integer> hull : hulls) {
                    candidates.add(tangent(plane, hull, here));
                }
                List<Integer> others = new ArrayList<>();
                for (int q : candidates) {
                    if (!wrap.contains(q)) {
                        others.add(q);
                    }
                }
                if (!others.isEmpty()) {
                    plane.markAll(others, "frontier");
                }
                int best = candidates.get(0);
                for (int k = 1; k < candidates.size(); k++) {
                    if (better(plane, here, candidates.get(k), best)) {
                        best = candidates.get(k);
                    }
                }
                if (!others.isEmpty()) {
                    plane.markAll(others, "idle");
                }
                if (best == start) {
                    for (int g = 0; g < groups.size(); g++) {
                        plane.path("group " + g, List.of(), false, null);
                    }
                    plane.path("wrap", List.of(), false, null);
                    plane.path("hull", positions(plane, wrap), true, "done");
                    t.set("corners", wrap.size());
                    return wrap;
                }
                wrap.add(best);
                plane.mark(best, "path");
                plane.extend("wrap", plane.x(best), plane.y(best));
            }

            t.note(m + " steps and the wrap is still open: the hull has more than " + m + " corners");
            for (int g = 0; g < groups.size(); g++) {
                plane.path("group " + g, List.of(), false, null);
            }
            m = m * m;
            attempt++;
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("rejected", "Inside its group's hull");
        t.legend("frontier", "Tangent from a group");
        t.legend("path", "Corner found");
        t.legend("active", "Wrap so far");
        t.legend("done", "Convex hull");
        TracedPlane plane = t.plane("plane", input.get("plane"));
        List<Integer> points = new ArrayList<>();
        List<Json> given = input.get("points").asList();
        for (int i = 0; i < given.size(); i++) {
            points.add(plane.add(given.get(i).get(0).asDouble(), given.get(i).get(1).asDouble(), name(i), "dot"));
        }
        chansAlgorithm(plane, t, points);
    }
}

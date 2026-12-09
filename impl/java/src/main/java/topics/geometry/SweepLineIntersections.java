// Bentley-Ottmann: every crossing among line segments, found by sweeping a vertical line from left to right.
//
// Everything is exact. Endpoints are whole numbers, and a crossing's x is kept as a fraction
// num / den, so events are ordered by cross-multiplying integers. Floating point is used only
// to tell the plane where to draw.
package topics.geometry;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Segments in general position: none vertical, no shared endpoints, no endpoint on another segment,
 * no three through one point, and no two events at the same x.
 */
public final class SweepLineIntersections {
    private enum Kind { LEFT, CROSSING, RIGHT }

    /**
     * Something happens where the sweep line reaches x = num / den (den &gt; 0). {@code a} is the
     * segment, for a crossing the one that is lower just before it; {@code b} is, for a crossing, the
     * one that is higher; {@code point} is the point in the plane that marks it.
     */
    private record Event(long num, long den, Kind kind, int a, int b, int point) {}

    private final Tracer t;
    private final TracedPlane plane;
    private final List<long[]> seg; // x1, y1, x2, y2 with x1 < x2
    private final List<Integer> status = new ArrayList<>(); // the segments the sweep line cuts, from bottom to top
    private final List<Event> events = new ArrayList<>(); // in increasing x: the sweep takes the first
    private final boolean[][] known; // crossings already scheduled
    private final List<int[]> crossings = new ArrayList<>();
    private int tested;

    public SweepLineIntersections(Tracer t, TracedPlane plane, List<long[]> segments) {
        this.t = t;
        this.plane = plane;
        this.seg = segments;
        this.known = new boolean[segments.size()][segments.size()];
    }

    /** Segment names: A, B, ..., Z, then A1, B1, ... */
    public static String name(int i) {
        String letter = String.valueOf((char) ('A' + i % 26));
        return i < 26 ? letter : letter + i / 26;
    }

    /** Positive when a -> b -> c turns left, negative when it turns right. */
    private static long orient(long ax, long ay, long bx, long by, long cx, long cy) {
        return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
    }

    // -- exact comparisons ------------------------------------------------------------

    /** Is segment s below segment u where the sweep line is, at x = num / den? */
    private boolean lower(int s, int u, long num, long den) {
        // On segment s, y = y1 + (x - x1) * dy / dx = (y1 * dx * den + (num - x1 * den) * dy) / (dx * den).
        long[] g = seg.get(s);
        long sNum = g[1] * (g[2] - g[0]) * den + (num - g[0] * den) * (g[3] - g[1]);
        long sDen = (g[2] - g[0]) * den;
        long[] h = seg.get(u);
        long uNum = h[1] * (h[2] - h[0]) * den + (num - h[0] * den) * (h[3] - h[1]);
        long uDen = (h[2] - h[0]) * den;
        return sNum * uDen < uNum * sDen;
    }

    /** Put an event into the queue, keeping it ordered by x. */
    private void schedule(Event e) {
        int i = events.size();
        while (i > 0 && e.num() * events.get(i - 1).den() < events.get(i - 1).num() * e.den()) {
            i--;
        }
        events.add(i, e);
    }

    // -- the sweep --------------------------------------------------------------------

    public List<int[]> sweep(List<Integer> leftPoints, List<Integer> rightPoints) {
        for (int s = 0; s < seg.size(); s++) {
            schedule(new Event(seg.get(s)[0], 1, Kind.LEFT, s, -1, leftPoints.get(s)));
            schedule(new Event(seg.get(s)[2], 1, Kind.RIGHT, s, -1, rightPoints.get(s)));
        }
        while (!events.isEmpty()) {
            Event e = events.remove(0);
            double x = (double) e.num() / e.den();
            plane.path("sweep", List.of(new double[] {x, plane.yMin()}, new double[] {x, plane.yMax()}), false, "pivot");
            if (e.kind() == Kind.LEFT) {
                arrive(e);
            } else if (e.kind() == Kind.RIGHT) {
                leave(e);
            } else {
                cross(e);
            }
        }
        plane.path("sweep", List.of(), false, null);
        return crossings;
    }

    /** A segment starts: put it in its place in the status and test it against its two new neighbours. */
    private void arrive(Event e) {
        int s = e.a();
        plane.mark(e.point(), "visited");
        int i = 0;
        while (i < status.size() && lower(status.get(i), s, e.num(), e.den())) {
            i++;
        }
        status.add(i, s);
        draw(s, "active");
        showStatus();
        if (i > 0) {
            test(status.get(i - 1), s, e);
        }
        if (i + 1 < status.size()) {
            test(s, status.get(i + 1), e);
        }
    }

    /** A segment ends: its two neighbours become neighbours of each other, so test them. */
    private void leave(Event e) {
        int s = e.a();
        plane.mark(e.point(), "visited");
        int i = status.indexOf(s);
        status.remove(i);
        draw(s, "done");
        showStatus();
        if (0 < i && i < status.size()) {
            test(status.get(i - 1), status.get(i), e);
        }
    }

    /** Two neighbours cross: report it, swap them, and test each against its new neighbour. */
    private void cross(Event e) {
        int a = e.a();
        int b = e.b();
        plane.mark(e.point(), "path");
        crossings.add(new int[] {a, b});
        t.set("crossings", crossings.size());
        int i = status.indexOf(a);
        status.set(i, b);
        status.set(i + 1, a);
        showStatus();
        if (i > 0) {
            test(status.get(i - 1), b, e);
        }
        if (i + 2 < status.size()) {
            test(a, status.get(i + 2), e);
        }
    }

    /** Segments s (below) and u (above) have just become neighbours. Do they cross ahead of the sweep? */
    private void test(int s, int u, Event now) {
        tested++;
        t.set("pairs tested", tested);
        draw(s, "frontier");
        draw(u, "frontier");
        long ax = seg.get(s)[0];
        long ay = seg.get(s)[1];
        long bx = seg.get(s)[2];
        long by = seg.get(s)[3];
        long cx = seg.get(u)[0];
        long cy = seg.get(u)[1];
        long dx = seg.get(u)[2];
        long dy = seg.get(u)[3];
        // They cross when each segment's ends lie on opposite sides of the other one.
        boolean crossing = (orient(ax, ay, bx, by, cx, cy) > 0) != (orient(ax, ay, bx, by, dx, dy) > 0)
                && (orient(cx, cy, dx, dy, ax, ay) > 0) != (orient(cx, cy, dx, dy, bx, by) > 0);
        if (crossing && !known[s][u]) {
            // The crossing is at (ax, ay) + t (bx - ax, by - ay) with t = cross(c - a, d - c) / cross(b - a, d - c).
            long den = (bx - ax) * (dy - cy) - (by - ay) * (dx - cx);
            long tNum = (cx - ax) * (dy - cy) - (cy - ay) * (dx - cx);
            long xNum = ax * den + (bx - ax) * tNum;
            long yNum = ay * den + (by - ay) * tNum;
            if (den < 0) {
                den = -den;
                xNum = -xNum;
                yNum = -yNum;
            }
            // Only a crossing to the right of the sweep line is news: those to the left are done.
            if (xNum * now.den() > now.num() * den) {
                known[s][u] = true;
                known[u][s] = true;
                int point = plane.add((double) xNum / den, (double) yNum / den, null, "diamond");
                plane.mark(point, "frontier");
                schedule(new Event(xNum, den, Kind.CROSSING, s, u, point));
            }
        }
        draw(s, "active");
        draw(u, "active");
    }

    // -- drawing ----------------------------------------------------------------------

    public void draw(int s, String state) {
        long[] g = seg.get(s);
        plane.path(name(s), List.of(new double[] {g[0], g[1]}, new double[] {g[2], g[3]}), false, state);
    }

    private void showStatus() {
        List<String> names = new ArrayList<>();
        for (int s : status) {
            names.add(name(s));
        }
        t.set("status", names.isEmpty() ? "empty" : String.join(", ", names));
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("plane", input.get("plane"));
        List<long[]> segments = new ArrayList<>();
        for (Json g : input.get("segments").asList()) {
            long x1 = g.get(0).asLong();
            long y1 = g.get(1).asLong();
            long x2 = g.get(2).asLong();
            long y2 = g.get(3).asLong();
            segments.add(x1 < x2 ? new long[] {x1, y1, x2, y2} : new long[] {x2, y2, x1, y1});
        }
        List<Integer> leftPoints = new ArrayList<>();
        List<Integer> rightPoints = new ArrayList<>();
        for (int s = 0; s < segments.size(); s++) {
            leftPoints.add(plane.add(segments.get(s)[0], segments.get(s)[1], name(s), "dot"));
            rightPoints.add(plane.add(segments.get(s)[2], segments.get(s)[3]));
        }
        SweepLineIntersections sweep = new SweepLineIntersections(t, plane, segments);
        for (int s = 0; s < segments.size(); s++) {
            sweep.draw(s, null);
        }
        t.set("brute force", segments.size() * (segments.size() - 1) / 2);
        t.set("pairs tested", 0);
        t.set("crossings", 0);
        sweep.sweep(leftPoints, rightPoints);
    }
}

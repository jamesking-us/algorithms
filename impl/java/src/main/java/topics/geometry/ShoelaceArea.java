// The shoelace formula: the signed area of a polygon from the cross products of its corners.
package topics.geometry;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ShoelaceArea {
    private ShoelaceArea() {}

    /** Point names: A, B, ..., Z, then A1, B1, ... */
    public static String name(int i) {
        String letter = String.valueOf((char) ('A' + i % 26));
        return i < 26 ? letter : letter + i / 26;
    }

    /**
     * Return twice the signed area of the polygon with corners (xs[i], ys[i]), listed in order.
     * Positive when the corners run counter-clockwise, negative when they run clockwise. Each edge
     * adds x * next y - next x * y: twice the signed area of the triangle from the origin to that edge.
     */
    public static long shoelace(TracedPlane plane, Tracer t, TracedGrid table, int[] xs, int[] ys) {
        int n = xs.length;
        long total = 0;
        for (int i = 0; i < n; i++) {
            int j = (i + 1) % n;
            plane.pair(i, j);
            int down = xs[i] * ys[j]; // one lace of the shoe: x times the next y
            int up = xs[j] * ys[i]; // the other lace: the next x times y
            int term = down - up;
            total += term;
            // The triangle from the origin to this edge counts with a plus when the edge goes
            // counter-clockwise around the origin, and with a minus when it goes clockwise.
            List<double[]> triangle = List.of(new double[] {0, 0}, new double[] {xs[i], ys[i]}, new double[] {xs[j], ys[j]});
            plane.path("triangle", triangle, true, term >= 0 ? "done" : "rejected");
            table.set(i, 2, down);
            table.set(i, 3, up);
            table.set(i, 4, term);
            table.set(i, 5, (int) total);
            t.set("twice the area", total);
        }
        plane.path("triangle", List.of(), false, null);
        return total;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Adds area");
        t.legend("rejected", "Takes area away");
        TracedPlane plane = t.plane("plane", input.get("plane"));
        List<Json> polygon = input.get("polygon").asList();
        int n = polygon.size();
        int[] xs = new int[n];
        int[] ys = new int[n];
        for (int i = 0; i < n; i++) {
            xs[i] = polygon.get(i).get(0).asInt();
            ys[i] = polygon.get(i).get(1).asInt();
        }
        List<String> names = new ArrayList<>();
        for (int i = 0; i < n; i++) {
            names.add(name(i));
        }
        for (int i = 0; i < n; i++) {
            plane.add(xs[i], ys[i], names.get(i), "dot");
        }
        plane.add(0, 0, "O", "diamond");
        List<double[]> outline = new ArrayList<>();
        for (int i = 0; i < n; i++) {
            outline.add(new double[] {xs[i], ys[i]});
        }
        plane.path("polygon", outline, true, null);
        TracedGrid table = t.table("terms", names, List.of("x", "y", "x × next y", "next x × y", "term", "sum"));
        for (int i = 0; i < n; i++) {
            table.set(i, 0, xs[i]);
            table.set(i, 1, ys[i]);
        }
        long total = shoelace(plane, t, table, xs, ys);
        // Half the sum is the area, and its sign says which way round the corners go.
        t.set("area", Math.abs(total) / 2.0);
        t.set("orientation", total > 0 ? "counter-clockwise" : total < 0 ? "clockwise" : "none: no area");
    }
}

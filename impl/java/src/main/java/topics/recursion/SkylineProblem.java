// The skyline problem by divide and conquer: outline each half of the buildings, then merge the two outlines.
//
// A skyline is a list of key points (x, height): from x on, until the next key point, the outline
// is at that height. It always ends at height 0.
package topics.recursion;

import algoviz.Json;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/** Computes the outline of a row of rectangular buildings and draws each merge on the plane. */
public final class SkylineProblem {
    /** From x on, the outline stands at height h. */
    public record KeyPoint(int x, int h) {}

    private final TracedPlane plane;
    private final Tracer t;
    private final List<int[]> buildings;

    private SkylineProblem(TracedPlane plane, Tracer t, List<int[]> buildings) {
        this.plane = plane;
        this.t = t;
        this.buildings = buildings;
    }

    /** Draw a skyline as a staircase: up or down at each key point, then flat to the next one. */
    private static void draw(TracedPlane plane, String name, List<KeyPoint> keyPoints, String state) {
        List<double[]> steps = new ArrayList<>();
        int height = 0;
        for (KeyPoint p : keyPoints) {
            steps.add(new double[] {p.x(), height});
            steps.add(new double[] {p.x(), p.h()});
            height = p.h();
        }
        plane.path(name, steps, false, state);
    }

    /** The skyline of buildings lo..hi. */
    private List<KeyPoint> outline(int lo, int hi) {
        t.enter("skyline", "lo", lo, "hi", hi);
        List<KeyPoint> result;
        if (lo == hi) {
            int[] b = buildings.get(lo);
            result = List.of(new KeyPoint(b[0], b[2]), new KeyPoint(b[1], 0)); // one building: up at its left wall, down at its right
        } else {
            int mid = (lo + hi) / 2;
            List<KeyPoint> first = outline(lo, mid);
            List<KeyPoint> second = outline(mid + 1, hi);
            result = merge(first, second);
        }
        t.exit();
        return result;
    }

    /** Sweep both skylines from left to right. At each key point the outline is the taller of the two. */
    private List<KeyPoint> merge(List<KeyPoint> first, List<KeyPoint> second) {
        draw(plane, "left skyline", first, "frontier");
        draw(plane, "right skyline", second, "pivot");
        plane.path("merged", List.of(), false, null);
        List<KeyPoint> merged = new ArrayList<>();
        int firstHeight = 0; // the height of each skyline just right of the sweep line
        int secondHeight = 0;
        int i = 0;
        int j = 0;
        while (i < first.size() || j < second.size()) {
            // The next key point of either skyline; at a shared x, both move on together.
            int x;
            if (j == second.size() || (i < first.size() && first.get(i).x() < second.get(j).x())) {
                x = first.get(i).x();
                firstHeight = first.get(i).h();
                i++;
            } else if (i == first.size() || second.get(j).x() < first.get(i).x()) {
                x = second.get(j).x();
                secondHeight = second.get(j).h();
                j++;
            } else {
                x = first.get(i).x();
                firstHeight = first.get(i).h();
                secondHeight = second.get(j).h();
                i++;
                j++;
            }
            plane.path("sweep", List.of(new double[] {x, plane.yMin()}, new double[] {x, plane.yMax()}), false, "active");
            int height = Math.max(firstHeight, secondHeight);
            t.set("left height", firstHeight);
            t.set("right height", secondHeight);
            if (merged.isEmpty() || merged.get(merged.size() - 1).h() != height) {
                // The outline changes height here: a new key point.
                int before = merged.isEmpty() ? 0 : merged.get(merged.size() - 1).h();
                merged.add(new KeyPoint(x, height));
                plane.extend("merged", x, before);
                plane.extend("merged", x, height);
            }
        }
        plane.path("sweep", List.of(), false, null);
        return merged;
    }

    /** Return the key points of the outline of the buildings, each given as {left, right, height}. */
    public static List<KeyPoint> skyline(TracedPlane plane, Tracer t, List<int[]> buildings) {
        for (int k = 0; k < buildings.size(); k++) {
            int left = buildings.get(k)[0];
            int right = buildings.get(k)[1];
            int height = buildings.get(k)[2];
            List<double[]> outline = List.of(new double[] {left, 0}, new double[] {right, 0},
                    new double[] {right, height}, new double[] {left, height});
            plane.path("building " + k, outline, true, "rejected");
        }
        if (buildings.isEmpty()) {
            return List.of();
        }
        List<KeyPoint> result = new SkylineProblem(plane, t, buildings).outline(0, buildings.size() - 1);
        plane.path("left skyline", List.of(), false, null);
        plane.path("right skyline", List.of(), false, null);
        plane.path("merged", List.of(), false, null);
        draw(plane, "skyline", result, "path");
        t.set("key points", result.size());
        return result;
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("city", input.get("plane"));
        List<int[]> buildings = input.get("buildings").asList().stream().map(Json::asIntArray).toList();
        skyline(plane, t, buildings);
    }
}

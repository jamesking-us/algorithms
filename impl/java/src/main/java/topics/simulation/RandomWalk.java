// Random walks on the square lattice: at every step, move one unit up, right, down or left at random.
//
// After n steps a walker is typically about the square root of n from where it started, not n:
// the steps point every which way and mostly cancel. A self-avoiding walk never steps onto a site
// it has already visited, and so can walk itself into a dead end.
package topics.simulation;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Set;

public final class RandomWalk {
    private RandomWalk() {}

    private static final int[] DX = {0, 1, 0, -1}; // up, right, down, left
    private static final int[] DY = {1, 0, -1, 0};
    private static final List<String> TRAILS = List.of("tree", "active", "done", "pivot"); // a colour for each walker's trail

    /** A lattice site. */
    public record Site(int x, int y) {}

    /** Several independent walkers, all starting at the origin and stepping together. Returns where they end. */
    public static List<Site> randomWalks(TracedPlane plane, TracedPlot chart, int walkers, int steps, Prng prng) {
        int[] x = new int[walkers];
        int[] y = new int[walkers];
        List<Integer> points = new ArrayList<>();
        for (int k = 0; k < walkers; k++) {
            points.add(plane.add(0, 0));
            plane.group(points.get(k), k);
            plane.path("walker " + (k + 1), List.of(new double[] {0, 0}), false, TRAILS.get(k % TRAILS.size()));
        }
        for (int n = 1; n <= steps; n++) {
            int total = 0; // the sum of the squared distances from the origin
            for (int k = 0; k < walkers; k++) {
                int d = prng.nextInt(4);
                x[k] += DX[d];
                y[k] += DY[d];
                plane.move(points.get(k), x[k], y[k]);
                plane.extend("walker " + (k + 1), x[k], y[k]);
                total += x[k] * x[k] + y[k] * y[k];
            }
            chart.add("distance", n, Math.sqrt((double) total / walkers));
            chart.add("√n", n, Math.sqrt(n));
        }
        List<Site> ends = new ArrayList<>();
        for (int k = 0; k < walkers; k++) {
            ends.add(new Site(x[k], y[k]));
        }
        return ends;
    }

    /**
     * One walker that only steps onto sites it has not visited. Stops after {@code steps} or when it is trapped.
     * Returns the sites it visited, in order.
     */
    public static List<Site> selfAvoidingWalk(TracedPlane plane, TracedPlot chart, Tracer t, int steps, Prng prng) {
        int x = 0;
        int y = 0;
        Set<Site> visited = new HashSet<>();
        visited.add(new Site(0, 0));
        List<Site> sites = new ArrayList<>(List.of(new Site(0, 0)));
        int walker = plane.add(0, 0);
        plane.group(walker, 0);
        plane.path("walker 1", List.of(new double[] {0, 0}), false, TRAILS.get(0));
        for (int n = 1; n <= steps; n++) {
            List<Integer> free = new ArrayList<>();
            for (int d = 0; d < 4; d++) {
                if (!visited.contains(new Site(x + DX[d], y + DY[d]))) {
                    free.add(d);
                }
            }
            if (free.isEmpty()) {
                plane.mark(walker, "rejected");
                t.note("Trapped after " + (n - 1) + " steps: every neighbouring site has been visited already.");
                break;
            }
            int d = free.get(prng.nextInt(free.size()));
            x += DX[d];
            y += DY[d];
            visited.add(new Site(x, y));
            sites.add(new Site(x, y));
            plane.move(walker, x, y);
            plane.extend("walker 1", x, y);
            t.set("choices", free.size());
            chart.add("distance", n, Math.sqrt(x * x + y * y));
            chart.add("√n", n, Math.sqrt(n));
        }
        return sites;
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("lattice", input.get("plane"));
        TracedPlot chart = t.plot("distance", List.of("distance", "√n"), "steps", "distance from the start");
        Prng prng = new Prng(input.get("seed").asLong());
        if (input.get("self_avoiding").asBoolean()) {
            selfAvoidingWalk(plane, chart, t, input.get("steps").asInt(), prng);
        } else {
            randomWalks(plane, chart, input.get("walkers").asInt(), input.get("steps").asInt(), prng);
        }
    }
}

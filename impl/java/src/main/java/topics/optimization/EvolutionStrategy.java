// The (1+1) evolution strategy: one parent, one mutated child per generation, and the better survives.
//
// The child is the parent plus Gaussian noise of standard deviation sigma, the step size. The
// step size adapts by the one-fifth success rule: after a success it grows by a factor `grow`,
// after a failure it shrinks by grow^(1/4). It settles where about one child in five succeeds:
// long steps while the way ahead is easy, short ones near the minimum.
package topics.optimization;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class EvolutionStrategy {
    private EvolutionStrategy() {}

    private static final double LN10 = 2.302585092994046;
    /** Corners of the polygon drawn for the circle of radius sigma. */
    private static final int RING = 24;

    /**
     * With dx = x − cx, f = dx² + stretch·(y − cy − bend·dx²)²: a round bowl when stretch is 1 and
     * bend 0, a long valley bent into a parabola otherwise. Its minimum is 0, at (cx, cy).
     */
    public record Surface(double cx, double cy, double stretch, double bend) {}

    /** The function to minimise. Lower is better. */
    public static double value(Surface s, double x, double y) {
        double dx = x - s.cx();
        double r = y - s.cy() - s.bend() * dx * dx;
        return dx * dx + s.stretch() * r * r;
    }

    private static double log10(double v) {
        return Fmath.log(Math.max(v, 1e-30)) / LN10;
    }

    /** Draw the circle of radius sigma round the parent: most children land within it. */
    private static void showReach(TracedPlane plane, List<double[]> ring, double x, double y, double sigma) {
        List<double[]> circle = new ArrayList<>();
        for (double[] p : ring) {
            circle.add(new double[] {x + sigma * p[0], y + sigma * p[1]});
        }
        plane.path("step size", circle, true, "frontier");
    }

    /** Run the strategy for a number of generations. Returns the final parent. */
    public static double[] evolve(TracedPlane plane, TracedPlot chart, Tracer t, Surface s, double startX,
            double startY, double sigma, double grow, int generations, Prng prng) {
        double shrink = Fmath.exp(-Fmath.log(grow) / 4.0); // grow^(-1/4): four failures undo one success
        List<double[]> ring = new ArrayList<>();
        for (int k = 0; k < RING; k++) {
            ring.add(new double[] {Fmath.cos(2.0 * Fmath.PI * k / RING), Fmath.sin(2.0 * Fmath.PI * k / RING)});
        }
        double x = startX;
        double y = startY;
        double here = value(s, x, y);
        int parent = plane.add(x, y, "parent", "dot");
        plane.path("trail", List.of(new double[] {x, y}), false, "path");
        showReach(plane, ring, x, y, sigma);
        chart.add("value", 0, log10(here));
        chart.add("step size", 0, log10(sigma));
        int successes = 0;

        for (int generation = 1; generation <= generations; generation++) {
            double cx = x + sigma * prng.nextGaussian();
            double cy = y + sigma * prng.nextGaussian();
            int child = plane.add(cx, cy, "child", "dot");
            plane.probe(child);
            double there = value(s, cx, cy);
            if (there <= here) { // the child is at least as good: it replaces the parent, and the steps grow
                x = cx;
                y = cy;
                here = there;
                plane.move(parent, x, y);
                plane.extend("trail", x, y);
                successes++;
                t.set("successes", successes);
                sigma = sigma * grow;
            } else { // the parent survives, and the steps shrink
                plane.mark(child, "rejected");
                sigma = sigma * shrink;
            }
            plane.remove(child);
            t.set("sigma", sigma);
            showReach(plane, ring, x, y, sigma);
            chart.add("value", generation, log10(here));
            chart.add("step size", generation, log10(sigma));
        }

        plane.mark(parent, "done");
        t.set("success rate", generations > 0 ? (double) successes / generations : 0.0);
        return new double[] {x, y};
    }

    public static void run(Json input, Tracer t) {
        Json given = input.get("surface");
        Surface s = new Surface(given.get(0).asDouble(), given.get(1).asDouble(), given.get(2).asDouble(),
                given.get(3).asDouble());
        TracedPlane plane = t.plane("landscape", input.get("plane"));
        plane.setField(41, 41, (x, y) -> Fmath.log(1.0 + value(s, x, y)), false);
        t.legend("path", "Parent's trail");
        t.legend("frontier", "Circle of radius sigma");
        t.legend("rejected", "Worse child");
        t.legend("done", "Final parent");
        t.note("The colours show log(1 + f), lower is better");
        TracedPlot chart = t.plot("progress", List.of("value", "step size"), "generation", "log₁₀");
        Json start = input.get("start");
        evolve(plane, chart, t, s, start.get(0).asDouble(), start.get(1).asDouble(), input.get("sigma").asDouble(),
                input.get("grow").asDouble(), input.get("generations").asInt(), new Prng(input.get("seed").asLong()));
    }
}

// Simulated annealing: a random walk that always accepts a rise and, while it is hot, often accepts a drop.
package topics.optimization;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class SimulatedAnnealing {
    private SimulatedAnnealing() {}

    /** One hill of the landscape: its centre, its height and how wide it spreads. */
    public record Hill(double cx, double cy, double tall, double wide) {}

    /** The landscape: a sum of smooth hills. This is what the walker tries to raise. */
    public static double height(List<Hill> hills, double x, double y) {
        double total = 0.0;
        for (Hill hill : hills) {
            double dx = x - hill.cx();
            double dy = y - hill.cy();
            total += hill.tall() * Fmath.exp(-(dx * dx + dy * dy) / (2.0 * hill.wide() * hill.wide()));
        }
        return total;
    }

    /** Walk for {@code steps} proposals, cooling after each one. Return the highest position visited, as {x, y}. */
    public static double[] simulatedAnnealing(TracedPlane plane, TracedPlot chart, Tracer t, List<Hill> hills,
            double[] start, double spread, double temperature, double cooling, int steps, Prng prng) {
        double x = start[0];
        double y = start[1];
        double here = height(hills, x, y);
        int walker = plane.add(x, y, "walker", "dot");
        plane.probe(walker);
        plane.path("trail", List.of(new double[] {x, y}), false, null);
        double bestX = x;
        double bestY = y;
        double bestHeight = here;
        t.set("best height", bestHeight);
        chart.add("height", 0, here);
        chart.add("heat", 0, temperature);
        int drops = 0;

        for (int step = 1; step <= steps; step++) {
            // Propose a random position near the walker, kept on the map.
            double newX = Math.min(Math.max(x + prng.nextGaussian() * spread, plane.xMin()), plane.xMax());
            double newY = Math.min(Math.max(y + prng.nextGaussian() * spread, plane.yMin()), plane.yMax());
            int proposal = plane.add(newX, newY, "proposal", "dot");
            plane.probe(proposal);
            double there = height(hills, newX, newY);

            // A rise is always accepted. A drop is accepted with a probability that shrinks
            // as the drop gets deeper and as the temperature falls.
            boolean accepted = there >= here;
            if (!accepted && prng.nextDouble() < Fmath.exp(-(here - there) / temperature)) {
                accepted = true;
                drops++;
                t.set("drops accepted", drops);
            }
            if (accepted) {
                x = newX;
                y = newY;
                here = there;
                plane.move(walker, x, y);
                plane.extend("trail", x, y);
            } else {
                plane.mark(proposal, "rejected");
            }
            plane.remove(proposal);

            if (here > bestHeight) {
                bestX = x;
                bestY = y;
                bestHeight = here;
                t.set("best height", bestHeight);
            }
            temperature = temperature * cooling;
            chart.add("height", step, here);
            chart.add("heat", step, temperature);
        }

        // The answer is the best position seen, which need not be where the walker stopped.
        if (here < bestHeight) {
            t.note("Return to the best position seen");
            plane.move(walker, bestX, bestY);
        }
        plane.mark(walker, "path");
        return new double[] {bestX, bestY};
    }

    public static void run(Json input, Tracer t) {
        List<Hill> hills = new ArrayList<>();
        for (Json hill : input.get("hills").asList()) {
            hills.add(new Hill(hill.get(0).asDouble(), hill.get(1).asDouble(), hill.get(2).asDouble(),
                    hill.get(3).asDouble()));
        }
        TracedPlane plane = t.plane("landscape", input.get("plane"));
        plane.setField(33, 33, (x, y) -> height(hills, x, y), true);
        TracedPlot chart = t.plot("progress", List.of("height", "heat"), "step", null);
        double[] start = {input.get("start").get(0).asDouble(), input.get("start").get(1).asDouble()};
        simulatedAnnealing(plane, chart, t, hills, start, input.get("spread").asDouble(),
                input.get("temperature").asDouble(), input.get("cooling").asDouble(), input.get("steps").asInt(),
                new Prng(input.get("seed").asLong()));
    }
}

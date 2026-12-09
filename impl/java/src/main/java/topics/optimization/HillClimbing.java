// Hill climbing: keep stepping to the highest neighbouring position until no neighbour is higher.
package topics.optimization;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class HillClimbing {
    private HillClimbing() {}

    /** One hill of the landscape: its centre, its height and how wide it spreads. */
    public record Hill(double cx, double cy, double tall, double wide) {}

    /** Where the neighbours of a position lie, in steps: north, east, south and west, then the four diagonals. */
    private static final int[][] DIRECTIONS = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}, {1, 1}, {1, -1}, {-1, -1}, {-1, 1}};

    /** The landscape: a sum of smooth hills. This is what the climber tries to raise. */
    public static double height(List<Hill> hills, double x, double y) {
        double total = 0.0;
        for (Hill hill : hills) {
            double dx = x - hill.cx();
            double dy = y - hill.cy();
            total += hill.tall() * Fmath.exp(-(dx * dx + dy * dy) / (2.0 * hill.wide() * hill.wide()));
        }
        return total;
    }

    /** Move the climber uphill until it stands on a local maximum. Return the height it reaches. */
    private static double climb(TracedPlane plane, Tracer t, List<Hill> hills, int climber, String trail,
            double step, int directions) {
        double here = height(hills, plane.x(climber), plane.y(climber));
        while (true) {
            t.set("height", here);
            // Look one step away in each direction and remember the highest neighbour that beats this position.
            int best = -1;
            double bestHeight = here;
            List<Integer> neighbours = new ArrayList<>();
            for (int d = 0; d < directions; d++) {
                double x = plane.x(climber) + DIRECTIONS[d][0] * step;
                double y = plane.y(climber) + DIRECTIONS[d][1] * step;
                if (x < plane.xMin() || x > plane.xMax() || y < plane.yMin() || y > plane.yMax()) {
                    continue; // there is no ground beyond the edge
                }
                int neighbour = plane.add(x, y);
                plane.probe(neighbour);
                neighbours.add(neighbour);
                double there = height(hills, x, y);
                if (there > bestHeight) {
                    best = neighbour;
                    bestHeight = there;
                }
            }

            if (best == -1) {
                t.note("No neighbour is higher: this is a local maximum");
                plane.removeAll(neighbours);
                return here;
            }
            plane.mark(best, "active");
            plane.move(climber, plane.x(best), plane.y(best));
            plane.extend(trail, plane.x(best), plane.y(best));
            plane.removeAll(neighbours);
            here = bestHeight;
        }
    }

    /** Climb from the start, then from {@code restarts} random places. Return the highest position reached, as {x, y}. */
    public static double[] hillClimbing(TracedPlane plane, Tracer t, List<Hill> hills, double[] start,
            double step, int directions, int restarts, Prng prng) {
        double x = start[0];
        double y = start[1];
        int best = -1;
        double bestHeight = 0.0;
        for (int attempt = 0; attempt <= restarts; attempt++) {
            if (attempt > 0) {
                // A restart: begin again somewhere chosen at random.
                t.set("climb", attempt + 1);
                x = plane.xMin() + prng.nextDouble() * (plane.xMax() - plane.xMin());
                y = plane.yMin() + prng.nextDouble() * (plane.yMax() - plane.yMin());
            }
            int climber = plane.add(x, y, "climber", "dot");
            plane.probe(climber);
            String trail = attempt == 0 ? "trail" : "trail " + (attempt + 1);
            plane.path(trail, List.of(new double[] {x, y}), false, null);
            double reached = climb(plane, t, hills, climber, trail, step, directions);

            // Keep whichever climber stands higher: the best so far, or this one.
            if (best == -1 || reached > bestHeight) {
                if (best != -1) {
                    plane.remove(best);
                }
                best = climber;
                bestHeight = reached;
                plane.mark(best, "done");
            } else {
                plane.remove(climber);
            }
            t.set("best height", bestHeight);
        }

        plane.mark(best, "path");
        return new double[] {plane.x(best), plane.y(best)};
    }

    public static void run(Json input, Tracer t) {
        List<Hill> hills = new ArrayList<>();
        for (Json hill : input.get("hills").asList()) {
            hills.add(new Hill(hill.get(0).asDouble(), hill.get(1).asDouble(), hill.get(2).asDouble(),
                    hill.get(3).asDouble()));
        }
        TracedPlane plane = t.plane("landscape", input.get("plane"));
        plane.setField(33, 33, (x, y) -> height(hills, x, y), true);
        double[] start = {input.get("start").get(0).asDouble(), input.get("start").get(1).asDouble()};
        hillClimbing(plane, t, hills, start, input.get("step").asDouble(), input.get("directions").asInt(),
                input.get("restarts").asInt(), new Prng(input.get("seed").asLong()));
    }
}

// Particle swarm: particles fly over a landscape, each drawn to its own best find and to the swarm's.
package topics.optimization;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ParticleSwarm {
    private ParticleSwarm() {}

    /** One hill of the landscape: its centre, its height and how wide it spreads. */
    public record Hill(double cx, double cy, double tall, double wide) {}

    /** The landscape: a sum of smooth hills. This is what the swarm tries to raise. */
    public static double height(List<Hill> hills, double x, double y) {
        double total = 0.0;
        for (Hill hill : hills) {
            double dx = x - hill.cx();
            double dy = y - hill.cy();
            total += hill.tall() * Fmath.exp(-(dx * dx + dy * dy) / (2.0 * hill.wide() * hill.wide()));
        }
        return total;
    }

    /** Return the best position any particle visited, as {x, y}. */
    public static double[] particleSwarm(TracedPlane plane, TracedPlot chart, Tracer t, List<Hill> hills,
            int size, int iterations, double inertia, double cognitive, double social, Prng prng) {
        int[] particles = new int[size];
        double[] vx = new double[size];
        double[] vy = new double[size];
        // Each particle remembers the best place it has been. The leader is the particle whose
        // memory is the highest of all, so its memory is the swarm's best.
        double[] bestX = new double[size];
        double[] bestY = new double[size];
        double[] bestHeight = new double[size];
        int leader = 0;
        double total = 0.0;
        for (int i = 0; i < size; i++) {
            double x = plane.xMin() + prng.nextDouble() * (plane.xMax() - plane.xMin());
            double y = plane.yMin() + prng.nextDouble() * (plane.yMax() - plane.yMin());
            particles[i] = plane.add(x, y);
            plane.probe(particles[i]);
            bestX[i] = x;
            bestY[i] = y;
            bestHeight[i] = height(hills, x, y);
            total += bestHeight[i];
            if (bestHeight[i] > bestHeight[leader]) {
                leader = i;
            }
        }
        plane.mark(particles[leader], "active");
        int best = plane.add(bestX[leader], bestY[leader], "best", "diamond");
        chart.add("best", 0, bestHeight[leader]);
        chart.add("mean", 0, total / size);

        for (int iteration = 1; iteration <= iterations; iteration++) {
            t.set("iteration", iteration);
            total = 0.0;
            for (int i = 0; i < size; i++) {
                double x = plane.x(particles[i]);
                double y = plane.y(particles[i]);
                // New velocity: some of the old one, plus a random pull towards the particle's
                // own best place, plus a random pull towards the swarm's best place.
                double own = prng.nextDouble();
                double swarm = prng.nextDouble();
                vx[i] = inertia * vx[i] + cognitive * own * (bestX[i] - x) + social * swarm * (bestX[leader] - x);
                own = prng.nextDouble();
                swarm = prng.nextDouble();
                vy[i] = inertia * vy[i] + cognitive * own * (bestY[i] - y) + social * swarm * (bestY[leader] - y);
                // Move, staying on the map.
                x = Math.min(Math.max(x + vx[i], plane.xMin()), plane.xMax());
                y = Math.min(Math.max(y + vy[i], plane.yMin()), plane.yMax());
                plane.move(particles[i], x, y);
                plane.probe(particles[i]);
                double here = height(hills, x, y);
                total += here;

                if (here > bestHeight[i]) {
                    bestX[i] = x;
                    bestY[i] = y;
                    bestHeight[i] = here;
                    if (here > bestHeight[leader]) {
                        // Another particle has beaten the swarm's best: it becomes the leader.
                        plane.mark(particles[leader], "idle");
                        leader = i;
                        plane.mark(particles[leader], "active");
                    }
                    if (i == leader) {
                        plane.move(best, x, y);
                    }
                }
            }
            chart.add("best", iteration, bestHeight[leader]);
            chart.add("mean", iteration, total / size);
        }

        plane.mark(best, "path");
        return new double[] {bestX[leader], bestY[leader]};
    }

    public static void run(Json input, Tracer t) {
        List<Hill> hills = new ArrayList<>();
        for (Json hill : input.get("hills").asList()) {
            hills.add(new Hill(hill.get(0).asDouble(), hill.get(1).asDouble(), hill.get(2).asDouble(),
                    hill.get(3).asDouble()));
        }
        TracedPlane plane = t.plane("landscape", input.get("plane"));
        plane.setField(33, 33, (x, y) -> height(hills, x, y), true);
        TracedPlot chart = t.plot("height", List.of("best", "mean"), "iteration", "height");
        particleSwarm(plane, chart, t, hills, input.get("particles").asInt(), input.get("iterations").asInt(),
                input.get("inertia").asDouble(), input.get("cognitive").asDouble(), input.get("social").asDouble(),
                new Prng(input.get("seed").asLong()));
    }
}

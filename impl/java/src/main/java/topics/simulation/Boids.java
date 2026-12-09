// Boids: a flock from three local rules, each boid steering by the neighbours it can see.
//
// Separation: move away from neighbours that are too close. Alignment: match the neighbours'
// average velocity. Cohesion: move towards the neighbours' average position. Every boid works out
// its new velocity from the flock as it was, then all of them move at once. The box wraps around:
// a boid that leaves on one side comes back on the other.
package topics.simulation;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Boids {
    private Boids() {}

    private static final double TAU = 6.283185307179586;

    /** The shorter way across a box that wraps around: a difference between -size/2 and size/2. */
    private static double wrapped(double d, double size) {
        if (d > size / 2.0) {
            return d - size;
        }
        if (d < -size / 2.0) {
            return d + size;
        }
        return d;
    }

    /** A coordinate that has left the box, brought back in on the other side. */
    private static double inside(double p, double low, double high) {
        if (p >= high) {
            return p - (high - low);
        }
        if (p < low) {
            return p + (high - low);
        }
        return p;
    }

    public record Weights(double separation, double alignment, double cohesion) {}

    /** A new velocity, and the neighbours that it was worked out from. */
    public record Steering(double vx, double vy, List<Integer> neighbours) {}

    public static final class Flock {
        final List<Double> x = new ArrayList<>();
        final List<Double> y = new ArrayList<>();
        final List<Double> vx = new ArrayList<>();
        final List<Double> vy = new ArrayList<>();
        final List<Integer> points = new ArrayList<>();
        final double speed;
        final double width;
        final double height;

        /** {@code count} boids at random places, flying in random directions. */
        public Flock(TracedPlane plane, int count, double speed, Prng prng) {
            this.speed = speed;
            width = plane.xMax() - plane.xMin();
            height = plane.yMax() - plane.yMin();
            for (int k = 0; k < count; k++) {
                double px = plane.xMin() + prng.nextDouble() * width;
                double py = plane.yMin() + prng.nextDouble() * height;
                double pvx = (2.0 * prng.nextDouble() - 1.0) * speed;
                double pvy = (2.0 * prng.nextDouble() - 1.0) * speed;
                x.add(px);
                y.add(py);
                vx.add(pvx);
                vy.add(pvy);
                points.add(plane.add(px, py));
            }
        }

        int size() {
            return x.size();
        }

        /** The new velocity of boid i, from the boids within {@code sight}. Also returns those neighbours. */
        Steering steer(int i, double sight, double personal, Weights weights) {
            List<Integer> neighbours = new ArrayList<>();
            double awayX = 0.0, awayY = 0.0; // pushes away from boids closer than `personal`
            double towardX = 0.0, towardY = 0.0; // the sum of the offsets to the neighbours
            double headingX = 0.0, headingY = 0.0; // the sum of the neighbours' velocities
            for (int j = 0; j < size(); j++) {
                if (j == i) {
                    continue;
                }
                double dx = wrapped(x.get(j) - x.get(i), width);
                double dy = wrapped(y.get(j) - y.get(i), height);
                double d2 = dx * dx + dy * dy; // squared distances: no square root needed to compare them
                if (d2 < sight * sight) {
                    neighbours.add(j);
                    towardX += dx;
                    towardY += dy;
                    headingX += vx.get(j);
                    headingY += vy.get(j);
                    if (d2 < personal * personal) {
                        awayX -= dx;
                        awayY -= dy;
                    }
                }
            }
            double newVx = vx.get(i) + weights.separation() * awayX;
            double newVy = vy.get(i) + weights.separation() * awayY;
            if (!neighbours.isEmpty()) {
                double count = neighbours.size();
                newVx += weights.alignment() * (headingX / count - vx.get(i)) + weights.cohesion() * (towardX / count);
                newVy += weights.alignment() * (headingY / count - vy.get(i)) + weights.cohesion() * (towardY / count);
            }
            return new Steering(newVx, newVy, neighbours);
        }

        /** Keep the direction, at cruising speed: boids turn, but neither stop nor race. */
        double[] cruise(double newVx, double newVy) {
            double speed2 = newVx * newVx + newVy * newVy;
            if (speed2 == 0.0) {
                return new double[] {newVx, newVy};
            }
            double scale = speed / Math.sqrt(speed2);
            return new double[] {newVx * scale, newVy * scale};
        }

        /** How well the flock is aligned: the length of the summed velocities over the summed speeds, 0 to 1. */
        double order() {
            double sumX = 0.0, sumY = 0.0, total = 0.0;
            for (int i = 0; i < size(); i++) {
                sumX += vx.get(i);
                sumY += vy.get(i);
                total += Math.sqrt(vx.get(i) * vx.get(i) + vy.get(i) * vy.get(i));
            }
            return total > 0.0 ? Math.sqrt(sumX * sumX + sumY * sumY) / total : 0.0;
        }
    }

    /** A hunter that flies straight across the box. Boids within {@code fear} of it flee. */
    static final class Predator {
        double x;
        double y;
        final double vx;
        final double vy;
        final double fear;
        final double flee;

        Predator(Json spec) {
            x = spec.get("at").get(0).asDouble();
            y = spec.get("at").get(1).asDouble();
            vx = spec.get("velocity").get(0).asDouble();
            vy = spec.get("velocity").get(1).asDouble();
            fear = spec.get("fear").asDouble();
            flee = spec.get("flee").asDouble();
        }
    }

    /** Sixteen points round a circle, to show how far a boid can see. */
    private static List<double[]> sightCircle(double x, double y, double radius) {
        List<double[]> out = new ArrayList<>();
        for (int k = 0; k < 16; k++) {
            out.add(new double[] {x + radius * Fmath.cos(TAU * k / 16), y + radius * Fmath.sin(TAU * k / 16)});
        }
        return out;
    }

    /** Run the flock for {@code frames} frames. Boid 0 is highlighted, with the neighbours it can see. */
    static void boids(TracedPlane plane, TracedPlot chart, Tracer t, Flock flock, int frames, double sight, double personal,
            Weights weights, Predator predator) {
        plane.mark(flock.points.get(0), "active");
        List<Integer> seen = new ArrayList<>();
        int hunter = predator != null ? plane.add(predator.x, predator.y, "predator", "diamond") : -1;
        plane.path("sight", sightCircle(flock.x.get(0), flock.y.get(0), sight), true, "active");
        chart.add("order", 0, flock.order());
        for (int frame = 1; frame <= frames; frame++) {
            t.set("frame", frame);
            List<Double> newVx = new ArrayList<>();
            List<Double> newVy = new ArrayList<>();
            for (int i = 0; i < flock.size(); i++) {
                Steering s = flock.steer(i, sight, personal, weights);
                double vx = s.vx();
                double vy = s.vy();
                if (predator != null) {
                    double dx = wrapped(predator.x - flock.x.get(i), flock.width);
                    double dy = wrapped(predator.y - flock.y.get(i), flock.height);
                    if (dx * dx + dy * dy < predator.fear * predator.fear) {
                        vx -= predator.flee * dx; // flee: steer straight away from the predator
                        vy -= predator.flee * dy;
                    }
                }
                double[] cruising = flock.cruise(vx, vy);
                newVx.add(cruising[0]);
                newVy.add(cruising[1]);
                if (i == 0 && (!seen.isEmpty() || !s.neighbours().isEmpty())) {
                    plane.markAll(seen, "idle");
                    seen = new ArrayList<>();
                    for (int j : s.neighbours()) {
                        seen.add(flock.points.get(j));
                    }
                    plane.markAll(seen, "frontier");
                }
            }
            // Every boid has decided; now they all move.
            for (int i = 0; i < flock.size(); i++) {
                flock.vx.set(i, newVx.get(i));
                flock.vy.set(i, newVy.get(i));
                flock.x.set(i, inside(flock.x.get(i) + flock.vx.get(i), plane.xMin(), plane.xMax()));
                flock.y.set(i, inside(flock.y.get(i) + flock.vy.get(i), plane.yMin(), plane.yMax()));
                plane.move(flock.points.get(i), flock.x.get(i), flock.y.get(i));
            }
            plane.path("sight", sightCircle(flock.x.get(0), flock.y.get(0), sight), true, "active");
            if (predator != null) {
                predator.x = inside(predator.x + predator.vx, plane.xMin(), plane.xMax());
                predator.y = inside(predator.y + predator.vy, plane.yMin(), plane.yMax());
                plane.move(hunter, predator.x, predator.y);
            }
            chart.add("order", frame, flock.order());
        }
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("box", input.get("plane"));
        TracedPlot chart = t.plot("alignment", List.of("order"), "frame", "order, 0 to 1");
        Flock flock = new Flock(plane, input.get("boids").asInt(), input.get("speed").asDouble(),
                new Prng(input.get("seed").asLong()));
        Weights weights = new Weights(input.get("separation").asDouble(), input.get("alignment").asDouble(),
                input.get("cohesion").asDouble());
        Predator predator = input.has("predator") ? new Predator(input.get("predator")) : null;
        boids(plane, chart, t, flock, input.get("frames").asInt(), input.get("sight").asDouble(),
                input.get("personal").asDouble(), weights, predator);
    }
}

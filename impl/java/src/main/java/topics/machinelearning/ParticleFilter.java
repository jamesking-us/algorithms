// Particle filter: locate a robot in a corridor by keeping many guesses, weighting them by what it senses and resampling.
//
// The robot knows the map, where the doors are, but not where it starts. Each particle is a guess at its
// position. Every step repeats three things. Move: each particle moves as the robot says it moved, plus some
// random slip. Weight: the robot measures its distance to the nearest door, and each particle is weighted by
// how likely that reading would be if the robot stood where the particle is. Resample: a new set of particles
// is drawn from the old, each chosen with probability proportional to its weight, so unlikely guesses die out
// and likely ones multiply.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.Arrays;
import java.util.List;

public final class ParticleFilter {
    private ParticleFilter() {}

    /** The distance from x to the closest door. */
    static double nearestDoor(double[] doors, double x) {
        double best = -1.0;
        for (double door : doors) {
            double d = door > x ? door - x : x - door;
            if (best < 0.0 || d < best) {
                best = d;
            }
        }
        return best;
    }

    /** How likely the reading is from position x: a bell curve around the true distance to the nearest door. */
    static double likelihood(double[] doors, double x, double reading, double noise) {
        double error = reading - nearestDoor(doors, x);
        return Fmath.exp(-(error * error) / (2.0 * noise * noise));
    }

    /** Systematic resampling: n evenly spaced pointers, one random offset, walked along the running total of weights. */
    static int[] resample(double[] weights, Prng prng) {
        int n = weights.length;
        double total = 0.0;
        for (double w : weights) {
            total += w;
        }
        double step = total / n;
        double pointer = prng.nextDouble() * step;
        int[] chosen = new int[n];
        double running = weights[0];
        int i = 0;
        for (int k = 0; k < n; k++) {
            while (pointer > running && i < n - 1) {
                i++;
                running += weights[i];
            }
            chosen[k] = i;
            pointer += step;
        }
        return chosen;
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "Robot");
        t.legend("path", "Door");
        TracedPlane plane = t.plane("corridor", input.get("plane"));
        double length = plane.xMax();
        List<Json> doorList = input.get("doors").asList();
        double[] doors = new double[doorList.size()];
        for (int d = 0; d < doors.length; d++) {
            doors[d] = doorList.get(d).asDouble();
        }
        for (int d = 0; d < doors.length; d++) {
            plane.path("door " + (d + 1), List.of(new double[] {doors[d], 0.0}, new double[] {doors[d], plane.yMax()}), false, "path");
        }
        Prng prng = new Prng(input.get("seed").asLong());
        int count = input.get("particles").asInt();
        double noise = input.get("sensor_noise").asDouble();
        double slip = input.get("motion_noise").asDouble();
        boolean resampling = input.get("resample").asBoolean();

        // With no idea where the robot is, the particles start spread evenly along the corridor, all equally likely.
        // A particle's height on the picture is its weight, as a fraction of the heaviest one's.
        double[] xs = new double[count];
        double[] weights = new double[count];
        int[] particles = new int[count];
        for (int k = 0; k < count; k++) {
            double x = (k + 0.5) * length / count;
            xs[k] = x;
            weights[k] = 1.0;
            particles[k] = plane.add(x, 1.0);
        }
        double robotX = input.get("start").asDouble();
        int robot = plane.add(robotX, 0.0, "robot", "diamond");
        plane.mark(robot, "target");
        if (!resampling) {
            t.note("Without resampling the particles never move to where the evidence points; only their weights change");
        }

        List<Json> moves = input.get("moves").asList();
        for (int step = 1; step <= moves.size(); step++) {
            t.set("step", step);
            // Move: the robot moves, and every particle makes the same move with its own random slip.
            double move = moves.get(step - 1).asDouble();
            robotX = robotX + move;
            plane.move(robot, robotX, 0.0);
            for (int k = 0; k < count; k++) {
                double slipK = prng.nextGaussian() * slip;
                double x = Math.min(Math.max(xs[k] + move + slipK, 0.0), length);
                xs[k] = x;
                plane.move(particles[k], x, weights[k]);
            }

            // Weight: the robot reads its distance to the nearest door, with noise, and each weight is
            // multiplied by how well its particle explains the reading.
            double error = prng.nextGaussian() * noise;
            double reading = Math.max(nearestDoor(doors, robotX) + error, 0.0);
            t.set("reading", reading);
            double heaviest = 0.0;
            for (int k = 0; k < count; k++) {
                weights[k] = weights[k] * likelihood(doors, xs[k], reading, noise);
                if (weights[k] > heaviest) {
                    heaviest = weights[k];
                }
            }
            if (heaviest == 0.0) {
                t.note("No particle explains the reading at all; the weights are reset to equal");
                heaviest = 1.0;
                Arrays.fill(weights, 1.0);
            }
            double total = 0.0;
            double squares = 0.0;
            double estimate = 0.0;
            for (int k = 0; k < count; k++) {
                weights[k] = weights[k] / heaviest; // only the ratios matter; this keeps them from underflowing
                plane.move(particles[k], xs[k], weights[k]);
                total += weights[k];
                squares += weights[k] * weights[k];
                estimate += weights[k] * xs[k];
            }
            t.set("estimate", estimate / total);
            t.set("effective particles", total * total / squares);

            // Resample: draw a new generation in proportion to the weights; they all weigh the same again.
            if (resampling) {
                int[] chosen = resample(weights, prng);
                double[] next = new double[count];
                for (int k = 0; k < count; k++) {
                    next[k] = xs[chosen[k]];
                }
                xs = next;
                Arrays.fill(weights, 1.0);
                for (int k = 0; k < count; k++) {
                    plane.move(particles[k], xs[k], 1.0);
                }
            }
        }
    }
}

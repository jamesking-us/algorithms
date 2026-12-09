// Self-organising map: a chain of units on the plane, each pulled towards the samples it wins and dragging its neighbours along.
//
// The units are numbered along the chain. For each sample, the unit closest to it (the winner, or best
// matching unit) moves part of the way towards it, and so do the units near the winner along the chain,
// by less the further along they are. The neighbourhood and the step size both shrink as training goes on:
// first the chain as a whole unfolds over the data, then each unit settles on its own patch.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class SelfOrganisingMap {
    private SelfOrganisingMap() {}

    /** The index of the unit closest to the sample; the earliest one if several are equally close. */
    static int winner(TracedPlane plane, List<Integer> units, int sample) {
        int best = 0;
        double bestDistance = 0.0;
        for (int u = 0; u < units.size(); u++) {
            double dx = plane.x(units.get(u)) - plane.x(sample);
            double dy = plane.y(units.get(u)) - plane.y(sample);
            double distance = dx * dx + dy * dy; // squared: the order is the same and no square root is needed
            if (u == 0 || distance < bestDistance) {
                best = u;
                bestDistance = distance;
            }
        }
        return best;
    }

    private static List<double[]> chain(TracedPlane plane, List<Integer> units) {
        List<double[]> positions = new ArrayList<>();
        for (int unit : units) {
            positions.add(new double[] {plane.x(unit), plane.y(unit)});
        }
        return positions;
    }

    /** Present {@code steps} random samples. Rate and neighbourhood width go from their first value to their second. */
    static void train(TracedPlane plane, Tracer t, List<Integer> units, List<Integer> samples, int steps,
            double[] rate, double[] width, Prng prng) {
        int reach = -1;
        for (int step = 0; step < steps; step++) {
            double progress = (double) step / steps;
            double learningRate = rate[0] + (rate[1] - rate[0]) * progress;
            double sigma = width[0] + (width[1] - width[0]) * progress;
            // Units more than two widths along the chain from the winner are left alone.
            int limit = 0;
            while ((limit + 1) * (limit + 1) <= 4.0 * sigma * sigma && limit + 1 < units.size()) {
                limit++;
            }
            if (limit != reach) {
                reach = limit;
                t.set("neighbourhood", reach);
            }

            int sample = samples.get(prng.nextInt(samples.size()));
            int best = winner(plane, units, sample);
            plane.pair(sample, units.get(best));
            for (int u = Math.max(0, best - reach); u < Math.min(units.size(), best + reach + 1); u++) {
                int d = u - best;
                double pull = learningRate * Fmath.exp(-(d * d) / (2.0 * sigma * sigma));
                double x = plane.x(units.get(u));
                double y = plane.y(units.get(u));
                plane.move(units.get(u), x + pull * (plane.x(sample) - x), y + pull * (plane.y(sample) - y));
            }
            plane.path("chain", chain(plane, units), false, null);
        }
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("data", input.get("plane"));
        List<Integer> samples = new ArrayList<>();
        for (Json sample : input.get("samples").asList()) {
            samples.add(plane.add(sample.get(0).asDouble(), sample.get(1).asDouble()));
        }
        Prng prng = new Prng(input.get("seed").asLong());

        // The units start in a small random cluster in the middle of the plane.
        double centreX = (plane.xMin() + plane.xMax()) / 2.0;
        double centreY = (plane.yMin() + plane.yMax()) / 2.0;
        double spread = (plane.xMax() - plane.xMin()) / 10.0;
        List<Integer> units = new ArrayList<>();
        int count = input.get("units").asInt();
        for (int u = 0; u < count; u++) {
            double x = centreX + (prng.nextDouble() - 0.5) * spread;
            double y = centreY + (prng.nextDouble() - 0.5) * spread;
            int unit = plane.add(x, y, Integer.toString(u + 1), "diamond");
            plane.group(unit, 0);
            units.add(unit);
        }
        plane.path("chain", chain(plane, units), false, null);
        double[] rate = {input.get("rate").get(0).asDouble(), input.get("rate").get(1).asDouble()};
        double[] width = {input.get("width").get(0).asDouble(), input.get("width").get(1).asDouble()};
        train(plane, t, units, samples, input.get("steps").asInt(), rate, width, prng);
    }
}

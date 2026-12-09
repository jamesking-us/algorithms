// Differential evolution (DE/rand/1/bin): move a population downhill by the differences between members.
package topics.optimization;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class DifferentialEvolution {
    private DifferentialEvolution() {}

    /**
     * A surface. With dx and dy measured from (cx, cy),
     * f = a·dx² + b·dy² + ripple·(2 − cos(frequency·dx) − cos(frequency·dy)).
     * It is a bowl with its lowest point, 0, at (cx, cy); a positive ripple adds a grid of dips to it.
     */
    public record Surface(double cx, double cy, double a, double b, double ripple, double frequency) {}

    /** The function to minimise. Lower is better. */
    public static double value(Surface surface, double x, double y) {
        double dx = x - surface.cx();
        double dy = y - surface.cy();
        double bowl = surface.a() * dx * dx + surface.b() * dy * dy;
        double dips = 2.0 - Fmath.cos(surface.frequency() * dx) - Fmath.cos(surface.frequency() * dy);
        return bowl + surface.ripple() * dips;
    }

    /** Three different members of the population, none of them the target. */
    public static int[] pickDonors(Prng prng, int size, int target) {
        List<Integer> donors = new ArrayList<>();
        while (donors.size() < 3) {
            int candidate = prng.nextInt(size);
            if (candidate != target && !donors.contains(candidate)) {
                donors.add(candidate);
            }
        }
        return new int[] {donors.get(0), donors.get(1), donors.get(2)};
    }

    /** The index of the smallest value; the earliest one if several are equal. */
    public static int lowest(List<Double> values) {
        int best = 0;
        for (int i = 1; i < values.size(); i++) {
            if (values.get(i) < values.get(best)) {
                best = i;
            }
        }
        return best;
    }

    /** Add this generation's best and mean value to the chart. */
    private static void record(TracedPlot chart, Tracer t, int generation, List<Double> values) {
        double total = 0.0;
        for (double v : values) {
            total += v;
        }
        double best = values.get(lowest(values));
        chart.add("best", generation, best);
        chart.add("mean", generation, total / values.size());
        t.set("best value", best);
    }

    /**
     * Return the best position found, as {x, y}. The population needs at least four members.
     *
     * <p>A member that is replaced moves at once, so later trials in the same generation already use it.
     * The first {@code detailed} generations are traced step by step; after that only the moves are.
     */
    public static double[] differentialEvolution(TracedPlane plane, TracedPlot chart, Tracer t, Surface surface,
            int size, int generations, double weight, double crossover, int detailed, Prng prng) {
        List<Integer> members = new ArrayList<>();
        List<Double> values = new ArrayList<>();
        for (int k = 0; k < size; k++) {
            double x = plane.xMin() + prng.nextDouble() * (plane.xMax() - plane.xMin());
            double y = plane.yMin() + prng.nextDouble() * (plane.yMax() - plane.yMin());
            int member = plane.add(x, y);
            plane.probe(member);
            members.add(member);
            values.add(value(surface, x, y));
        }
        record(chart, t, 0, values);

        for (int generation = 1; generation <= generations; generation++) {
            t.set("generation", generation);
            for (int target = 0; target < size; target++) {
                if (generation > detailed) {
                    t.pause(); // the steps below still happen, but are no longer recorded
                }
                plane.mark(members.get(target), "active");
                int[] donors = pickDonors(prng, size, target);
                int base = donors[0];
                int first = donors[1];
                int second = donors[2];

                // Mutation: start from one donor and add a scaled copy of the step between the other two.
                double baseX = plane.x(members.get(base));
                double baseY = plane.y(members.get(base));
                double firstX = plane.x(members.get(first));
                double firstY = plane.y(members.get(first));
                double secondX = plane.x(members.get(second));
                double secondY = plane.y(members.get(second));
                double mutantX = baseX + weight * (firstX - secondX);
                double mutantY = baseY + weight * (firstY - secondY);
                plane.path("difference", List.of(new double[] {secondX, secondY}, new double[] {firstX, firstY}),
                        false, null);
                plane.path("mutation", List.of(new double[] {baseX, baseY}, new double[] {mutantX, mutantY}), false,
                        "active");

                // Crossover: the trial takes each coordinate from the mutant with probability
                // `crossover`, and otherwise from the target. One coordinate, chosen at random,
                // always comes from the mutant, so the trial is never a copy of the target.
                int forced = prng.nextInt(2);
                double chanceX = prng.nextDouble();
                double chanceY = prng.nextDouble();
                double trialX = forced == 0 || chanceX < crossover ? mutantX : plane.x(members.get(target));
                double trialY = forced == 1 || chanceY < crossover ? mutantY : plane.y(members.get(target));
                // A trial that would leave the map is held at its edge.
                trialX = Math.min(Math.max(trialX, plane.xMin()), plane.xMax());
                trialY = Math.min(Math.max(trialY, plane.yMin()), plane.yMax());
                int trial = plane.add(trialX, trialY, "trial", "dot");
                plane.probe(trial);
                double trialValue = value(surface, trialX, trialY);
                plane.remove(trial);
                plane.mark(members.get(target), "idle");
                t.resume();

                // Selection: the target moves to the trial's position if that is at least as good.
                if (trialValue <= values.get(target)) {
                    plane.move(members.get(target), trialX, trialY);
                    values.set(target, trialValue);
                }
            }

            if (generation == Math.min(detailed, generations)) {
                plane.path("difference", List.of(), false, null);
                plane.path("mutation", List.of(), false, null);
                if (generations > detailed) {
                    t.note("Later generations repeat these steps. From here on only the members that move are shown");
                }
            }
            record(chart, t, generation, values);
        }

        int best = lowest(values);
        plane.mark(members.get(best), "path");
        return new double[] {plane.x(members.get(best)), plane.y(members.get(best))};
    }

    public static void run(Json input, Tracer t) {
        Json shape = input.get("surface");
        Surface surface = new Surface(shape.get(0).asDouble(), shape.get(1).asDouble(), shape.get(2).asDouble(),
                shape.get(3).asDouble(), shape.get(4).asDouble(), shape.get(5).asDouble());
        TracedPlane plane = t.plane("landscape", input.get("plane"));
        plane.setField(41, 41, (x, y) -> value(surface, x, y), false);
        t.note("Lower is better: the population is looking for the lowest ground");
        TracedPlot chart = t.plot("value", List.of("best", "mean"), "generation", "value");
        differentialEvolution(plane, chart, t, surface, input.get("population").asInt(),
                input.get("generations").asInt(), input.get("weight").asDouble(), input.get("crossover").asDouble(),
                input.get("detailed_generations").asInt(), new Prng(input.get("seed").asLong()));
    }
}

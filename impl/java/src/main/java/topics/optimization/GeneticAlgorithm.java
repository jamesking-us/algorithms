// A genetic algorithm: breed a population of candidate answers towards the top of a landscape.
package topics.optimization;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class GeneticAlgorithm {
    private GeneticAlgorithm() {}

    /** One hill of the landscape: its centre, its height and how wide it spreads. */
    public record Hill(double cx, double cy, double tall, double wide) {}

    /** The landscape: a sum of smooth hills. This is the fitness the algorithm tries to raise. */
    public static double height(List<Hill> hills, double x, double y) {
        double total = 0.0;
        for (Hill hill : hills) {
            double dx = x - hill.cx();
            double dy = y - hill.cy();
            total += hill.tall() * Fmath.exp(-(dx * dx + dy * dy) / (2.0 * hill.wide() * hill.wide()));
        }
        return total;
    }

    /** The index of the largest fitness; the earliest one if several are equal. */
    public static int fittest(List<Double> fitness) {
        int best = 0;
        for (int i = 1; i < fitness.size(); i++) {
            if (fitness.get(i) > fitness.get(best)) {
                best = i;
            }
        }
        return best;
    }

    /** Selection: pick two individuals at random and return the fitter one. */
    private static int tournament(TracedPlane plane, Prng prng, List<Integer> population, List<Double> fitness) {
        int a = prng.nextInt(population.size());
        int b = prng.nextInt(population.size());
        plane.pair(population.get(a), population.get(b));
        int winner = fitness.get(a) >= fitness.get(b) ? a : b;
        plane.mark(population.get(winner), "active");
        return winner;
    }

    /** Mutation: now and then, nudge a gene by a random amount. The result stays within bounds. */
    private static double mutate(Prng prng, double gene, double rate, double spread, double low, double high) {
        if (prng.nextDouble() < rate) {
            gene += prng.nextGaussian() * spread;
        }
        return Math.min(Math.max(gene, low), high);
    }

    /** Add this generation's best and mean fitness to the chart. */
    private static void record(TracedPlot chart, Tracer t, int generation, List<Double> fitness) {
        double total = 0.0;
        for (double value : fitness) {
            total += value;
        }
        double best = fitness.get(fittest(fitness));
        chart.add("best", generation, best);
        chart.add("mean", generation, total / fitness.size());
        t.set("best fitness", best);
    }

    /** Return the best position found, as {x, y}. An individual's two genes are its x and y. */
    public static double[] geneticAlgorithm(TracedPlane plane, TracedPlot chart, Tracer t, List<Hill> hills,
            int size, int generations, double rate, double spread, Prng prng) {
        List<Integer> population = new ArrayList<>();
        List<Double> fitness = new ArrayList<>();
        for (int k = 0; k < size; k++) {
            double x = plane.xMin() + prng.nextDouble() * (plane.xMax() - plane.xMin());
            double y = plane.yMin() + prng.nextDouble() * (plane.yMax() - plane.yMin());
            int individual = plane.add(x, y);
            plane.probe(individual);
            population.add(individual);
            fitness.add(height(hills, x, y));
        }
        record(chart, t, 0, fitness);

        for (int generation = 1; generation <= generations; generation++) {
            t.set("generation", generation);
            // Elitism: the best individual passes to the next generation unchanged.
            int elite = fittest(fitness);
            int child = plane.add(plane.x(population.get(elite)), plane.y(population.get(elite)));
            plane.mark(child, "frontier");
            List<Integer> children = new ArrayList<>(List.of(child));
            List<Double> childFitness = new ArrayList<>(List.of(fitness.get(elite)));

            while (children.size() < size) {
                int first = tournament(plane, prng, population, fitness);
                int second = tournament(plane, prng, population, fitness);
                // Crossover: each gene comes from one parent or the other.
                int xParent = prng.nextInt(2) == 0 ? first : second;
                int yParent = prng.nextInt(2) == 0 ? first : second;
                double x = plane.x(population.get(xParent));
                double y = plane.y(population.get(yParent));
                child = plane.add(x, y);
                plane.mark(child, "frontier");
                double mutatedX = mutate(prng, x, rate, spread, plane.xMin(), plane.xMax());
                double mutatedY = mutate(prng, y, rate, spread, plane.yMin(), plane.yMax());
                if (mutatedX != x || mutatedY != y) {
                    plane.move(child, mutatedX, mutatedY);
                }
                plane.probe(child);
                children.add(child);
                childFitness.add(height(hills, mutatedX, mutatedY));
                plane.mark(population.get(first), "idle");
                plane.mark(population.get(second), "idle");
            }

            // The children replace their parents.
            plane.removeAll(population);
            plane.markAll(children, "idle");
            population = children;
            fitness = childFitness;
            record(chart, t, generation, fitness);
        }

        int best = fittest(fitness);
        plane.mark(population.get(best), "path");
        return new double[] {plane.x(population.get(best)), plane.y(population.get(best))};
    }

    public static void run(Json input, Tracer t) {
        List<Hill> hills = new ArrayList<>();
        for (Json hill : input.get("hills").asList()) {
            hills.add(new Hill(hill.get(0).asDouble(), hill.get(1).asDouble(), hill.get(2).asDouble(),
                    hill.get(3).asDouble()));
        }
        TracedPlane plane = t.plane("landscape", input.get("plane"));
        plane.setField(33, 33, (x, y) -> height(hills, x, y), true);
        TracedPlot chart = t.plot("fitness", List.of("best", "mean"), "generation", "fitness");
        geneticAlgorithm(plane, chart, t, hills, input.get("population").asInt(), input.get("generations").asInt(),
                input.get("mutation_rate").asDouble(), input.get("mutation_spread").asDouble(),
                new Prng(input.get("seed").asLong()));
    }
}

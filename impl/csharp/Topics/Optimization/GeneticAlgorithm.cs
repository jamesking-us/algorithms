// A genetic algorithm: breed a population of candidate answers towards the top of a landscape.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class GeneticAlgorithm
{
    public readonly record struct Hill(double Cx, double Cy, double Tall, double Wide);

    /// <summary>The landscape: a sum of smooth hills. This is the fitness the algorithm tries to raise.</summary>
    public static double Height(IReadOnlyList<Hill> hills, double x, double y)
    {
        double total = 0.0;
        foreach (Hill hill in hills)
        {
            double dx = x - hill.Cx;
            double dy = y - hill.Cy;
            total += hill.Tall * Fmath.Exp(-(dx * dx + dy * dy) / (2.0 * hill.Wide * hill.Wide));
        }
        return total;
    }

    /// <summary>The index of the largest fitness; the earliest one if several are equal.</summary>
    public static int Fittest(List<double> fitness)
    {
        int best = 0;
        for (int i = 1; i < fitness.Count; i++)
        {
            if (fitness[i] > fitness[best])
            {
                best = i;
            }
        }
        return best;
    }

    /// <summary>Selection: pick two individuals at random and return the fitter one.</summary>
    private static int Tournament(TracedPlane plane, Prng prng, List<int> population, List<double> fitness)
    {
        int a = prng.NextInt(population.Count);
        int b = prng.NextInt(population.Count);
        plane.Pair(population[a], population[b]);
        int winner = fitness[a] >= fitness[b] ? a : b;
        plane.Mark(population[winner], "active");
        return winner;
    }

    /// <summary>Mutation: now and then, nudge a gene by a random amount. The result stays within bounds.</summary>
    private static double Mutate(Prng prng, double gene, double rate, double spread, double low, double high)
    {
        if (prng.NextDouble() < rate)
        {
            gene += prng.NextGaussian() * spread;
        }
        return Math.Min(Math.Max(gene, low), high);
    }

    /// <summary>Add this generation's best and mean fitness to the chart.</summary>
    private static void Record(TracedPlot chart, Tracer t, int generation, List<double> fitness)
    {
        double total = 0.0;
        foreach (double value in fitness)
        {
            total += value;
        }
        double best = fitness[Fittest(fitness)];
        chart.Add("best", generation, best);
        chart.Add("mean", generation, total / fitness.Count);
        t.Set("best fitness", best);
    }

    /// <summary>Return the best position found. An individual's two genes are its x and y.</summary>
    public static (double X, double Y) Evolve(TracedPlane plane, TracedPlot chart, Tracer t, IReadOnlyList<Hill> hills,
        int size, int generations, double rate, double spread, Prng prng)
    {
        var population = new List<int>();
        var fitness = new List<double>();
        for (int k = 0; k < size; k++)
        {
            double x = plane.XMin + prng.NextDouble() * (plane.XMax - plane.XMin);
            double y = plane.YMin + prng.NextDouble() * (plane.YMax - plane.YMin);
            int individual = plane.Add(x, y);
            plane.Probe(individual);
            population.Add(individual);
            fitness.Add(Height(hills, x, y));
        }
        Record(chart, t, 0, fitness);

        for (int generation = 1; generation <= generations; generation++)
        {
            t.Set("generation", generation);
            // Elitism: the best individual passes to the next generation unchanged.
            int elite = Fittest(fitness);
            int child = plane.Add(plane.X(population[elite]), plane.Y(population[elite]));
            plane.Mark(child, "frontier");
            var children = new List<int> { child };
            var childFitness = new List<double> { fitness[elite] };

            while (children.Count < size)
            {
                int first = Tournament(plane, prng, population, fitness);
                int second = Tournament(plane, prng, population, fitness);
                // Crossover: each gene comes from one parent or the other.
                int xParent = prng.NextInt(2) == 0 ? first : second;
                int yParent = prng.NextInt(2) == 0 ? first : second;
                double x = plane.X(population[xParent]);
                double y = plane.Y(population[yParent]);
                child = plane.Add(x, y);
                plane.Mark(child, "frontier");
                double mutatedX = Mutate(prng, x, rate, spread, plane.XMin, plane.XMax);
                double mutatedY = Mutate(prng, y, rate, spread, plane.YMin, plane.YMax);
                if (mutatedX != x || mutatedY != y)
                {
                    plane.Move(child, mutatedX, mutatedY);
                }
                plane.Probe(child);
                children.Add(child);
                childFitness.Add(Height(hills, mutatedX, mutatedY));
                plane.Mark(population[first], "idle");
                plane.Mark(population[second], "idle");
            }

            // The children replace their parents.
            plane.RemoveAll(population);
            plane.MarkAll(children, "idle");
            population = children;
            fitness = childFitness;
            Record(chart, t, generation, fitness);
        }

        int best = Fittest(fitness);
        plane.Mark(population[best], "path");
        return (plane.X(population[best]), plane.Y(population[best]));
    }

    public static void Run(JsonElement input, Tracer t)
    {
        List<Hill> hills = input.GetProperty("hills").EnumerateArray()
            .Select(h => new Hill(h[0].GetDouble(), h[1].GetDouble(), h[2].GetDouble(), h[3].GetDouble()))
            .ToList();
        TracedPlane plane = t.Plane("landscape", input.GetProperty("plane"));
        plane.SetField(33, 33, (x, y) => Height(hills, x, y), relief: true);
        TracedPlot chart = t.Plot("fitness", ["best", "mean"], "generation", "fitness");
        Evolve(plane, chart, t, hills, input.GetProperty("population").GetInt32(),
            input.GetProperty("generations").GetInt32(), input.GetProperty("mutation_rate").GetDouble(),
            input.GetProperty("mutation_spread").GetDouble(), new Prng(input.GetProperty("seed").GetUInt64()));
    }
}

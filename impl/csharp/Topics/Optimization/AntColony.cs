// Ant colony optimisation: ants build tours by chance, favouring short roads and roads on good tours.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class AntColony
{
    /// <summary>The straight-line distance between every pair of cities.</summary>
    public static double[][] RoadLengths(double[] xs, double[] ys)
    {
        int n = xs.Length;
        var length = new double[n][];
        for (int i = 0; i < n; i++)
        {
            length[i] = new double[n];
            for (int j = 0; j < n; j++)
            {
                double dx = xs[i] - xs[j];
                double dy = ys[i] - ys[j];
                length[i][j] = Math.Sqrt(dx * dx + dy * dy);
            }
        }
        return length;
    }

    /// <summary>The base multiplied by itself <c>exponent</c> times. The exponents here are small whole numbers.</summary>
    public static double Power(double @base, int exponent)
    {
        double result = 1.0;
        for (int k = 0; k < exponent; k++)
        {
            result *= @base;
        }
        return result;
    }

    /// <summary>The length of a round trip through the cities in the order given.</summary>
    public static double TourLength(double[][] length, List<int> tour)
    {
        double total = 0.0;
        for (int k = 0; k < tour.Count; k++)
        {
            total += length[tour[k]][tour[(k + 1) % tour.Count]];
        }
        return total;
    }

    /// <summary>The positions of a tour's cities, in the order it visits them.</summary>
    private static List<(double X, double Y)> Route(double[] xs, double[] ys, List<int> tour)
    {
        var positions = new List<(double X, double Y)>();
        foreach (int city in tour)
        {
            positions.Add((xs[city], ys[city]));
        }
        return positions;
    }

    /// <summary>One ant's tour: from a random city, keep choosing the next city by chance, weighted by appeal.</summary>
    public static List<int> BuildTour(TracedPlane plane, IReadOnlyList<int> cities, double[][] length,
        double[][] pheromone, int alpha, int beta, Prng prng)
    {
        int n = cities.Count;
        int current = prng.NextInt(n);
        var visited = new bool[n];
        visited[current] = true;
        var tour = new List<int> { current };
        plane.Mark(cities[current], "active");
        plane.Path("ant tour", [(plane.X(cities[current]), plane.Y(cities[current]))], state: "frontier");

        while (tour.Count < n)
        {
            // The appeal of a road is the strength of its trail to the power alpha
            // times its nearness (one over its length) to the power beta.
            var appeal = new double[n];
            double total = 0.0;
            for (int city = 0; city < n; city++)
            {
                if (!visited[city])
                {
                    double trail = Power(pheromone[current][city], alpha);
                    double nearness = Power(1.0 / length[current][city], beta);
                    appeal[city] = trail * nearness;
                    total += appeal[city];
                }
            }

            // Spin a wheel on which every city still to visit has a slice as wide as its appeal.
            double spin = prng.NextDouble() * total;
            int chosen = -1;
            for (int city = 0; city < n; city++)
            {
                if (!visited[city])
                {
                    chosen = city;
                    spin -= appeal[city];
                    if (spin < 0.0)
                    {
                        break;
                    }
                }
            }

            visited[chosen] = true;
            tour.Add(chosen);
            current = chosen;
            plane.Mark(cities[current], "active");
            plane.Extend("ant tour", plane.X(cities[current]), plane.Y(cities[current]));
        }

        plane.MarkAll(cities, "idle");
        return tour;
    }

    /// <summary>For the picture only: the strongest trail that passes near a position, fading away from its road.</summary>
    public static double TrailNear(double[] xs, double[] ys, double[][] pheromone, double x, double y)
    {
        const double reach = 0.045; // how far from a road its trail is still drawn
        double strongest = 0.0;
        int n = xs.Length;
        for (int i = 0; i < n; i++)
        {
            for (int j = i + 1; j < n; j++)
            {
                // How far along the road from i to j is the place on it nearest to (x, y)?
                double roadX = xs[j] - xs[i];
                double roadY = ys[j] - ys[i];
                double along = ((x - xs[i]) * roadX + (y - ys[i]) * roadY) / (roadX * roadX + roadY * roadY);
                if (along < 0.0)
                {
                    along = 0.0;
                }
                if (along > 1.0)
                {
                    along = 1.0;
                }
                double dx = x - (xs[i] + along * roadX);
                double dy = y - (ys[i] + along * roadY);
                double shown = pheromone[i][j] * (1.0 - (dx * dx + dy * dy) / (reach * reach));
                if (shown > strongest)
                {
                    strongest = shown;
                }
            }
        }
        return Math.Floor(strongest * 100.0) / 100.0; // hundredths are plenty for a picture
    }

    /// <summary>Return the shortest tour any ant found, and its length. The cities must all be in different places.</summary>
    public static (List<int> Tour, double Length) Colony(TracedPlane plane, TracedPlot chart, Tracer t,
        IReadOnlyList<int> cities, int ants, int iterations, int alpha, int beta, double evaporation, double deposit,
        Prng prng)
    {
        int n = cities.Count;
        var xs = new double[n];
        var ys = new double[n];
        for (int k = 0; k < n; k++)
        {
            xs[k] = plane.X(cities[k]);
            ys[k] = plane.Y(cities[k]);
        }
        double[][] length = RoadLengths(xs, ys);
        var pheromone = new double[n][];
        for (int i = 0; i < n; i++)
        {
            pheromone[i] = new double[n];
            Array.Fill(pheromone[i], 1.0); // every road starts with the same trail
        }
        plane.SetField(49, 49, (x, y) => TrailNear(xs, ys, pheromone, x, y));
        var bestTour = new List<int>();
        double bestLength = 0.0;

        for (int iteration = 1; iteration <= iterations; iteration++)
        {
            t.Set("iteration", iteration);
            var tours = new List<List<int>>();
            var lengths = new List<double>();
            double total = 0.0;
            for (int ant = 0; ant < ants; ant++)
            {
                if (iteration > 1)
                {
                    t.Pause(); // after the first iteration only the finished tour is shown
                }
                List<int> tour = BuildTour(plane, cities, length, pheromone, alpha, beta, prng);
                t.Resume();
                double travelled = TourLength(length, tour);
                plane.Path("ant tour", Route(xs, ys, tour), closed: true, state: "frontier");
                t.Set("tour length", travelled);
                if (bestTour.Count == 0 || travelled < bestLength)
                {
                    bestTour = tour;
                    bestLength = travelled;
                    plane.Path("best tour", Route(xs, ys, tour), closed: true, state: "path");
                    t.Set("best length", bestLength);
                }
                tours.Add(tour);
                lengths.Add(travelled);
                total += travelled;
            }

            // Every trail fades a little, then each ant strengthens the roads of its own tour:
            // the shorter the tour, the more it lays down.
            double kept = 1.0 - evaporation;
            for (int i = 0; i < n; i++)
            {
                for (int j = 0; j < n; j++)
                {
                    pheromone[i][j] *= kept;
                }
            }
            for (int ant = 0; ant < ants; ant++)
            {
                for (int k = 0; k < n; k++)
                {
                    int a = tours[ant][k];
                    int b = tours[ant][(k + 1) % n];
                    pheromone[a][b] += deposit / lengths[ant];
                    pheromone[b][a] = pheromone[a][b];
                }
            }
            plane.SetField(49, 49, (x, y) => TrailNear(xs, ys, pheromone, x, y));
            chart.Add("best", iteration, bestLength);
            chart.Add("mean", iteration, total / ants);
            if (iteration == 1 && iterations > 1)
            {
                t.Note("That iteration showed every choice. From here on each ant's finished tour is drawn in one step");
            }
        }

        plane.Path("ant tour", []);
        return (bestTour, bestLength);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("map", input.GetProperty("plane"));
        var cities = new List<int>();
        foreach (JsonElement city in input.GetProperty("cities").EnumerateArray())
        {
            cities.Add(plane.Add(city.GetProperty("x").GetDouble(), city.GetProperty("y").GetDouble(),
                label: city.GetProperty("label").GetString()));
        }
        TracedPlot chart = t.Plot("length", ["best", "mean"], "iteration", "tour length");
        Colony(plane, chart, t, cities, input.GetProperty("ants").GetInt32(), input.GetProperty("iterations").GetInt32(),
            input.GetProperty("alpha").GetInt32(), input.GetProperty("beta").GetInt32(),
            input.GetProperty("evaporation").GetDouble(), input.GetProperty("deposit").GetDouble(),
            new Prng(input.GetProperty("seed").GetUInt64()));
    }
}

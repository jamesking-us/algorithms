// 2-opt: improve a travelling-salesman tour by exchanging two of its edges, until no exchange helps.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class TwoOpt
{
    // An exchange must save more than rounding error. Without this margin two tours of equal length
    // could be exchanged for one another for ever.
    private const double Margin = 1e-9;

    /// <summary>City names: A, B, ..., Z, then A1, B1, ...</summary>
    public static string Name(int i)
    {
        string letter = ((char)('A' + i % 26)).ToString();
        return i < 26 ? letter : letter + (i / 26);
    }

    /// <summary>
    /// The square root by Newton's iteration.
    ///
    /// A tour's length is a sum of distances, so unlike most of geometry this needs real square roots.
    /// Newton's iteration is written out, with a fixed number of steps, so that all four languages of
    /// this site compute exactly the same lengths. In your own code, call Math.Sqrt.
    /// </summary>
    public static double SquareRoot(double value)
    {
        if (value <= 0.0)
        {
            return 0.0;
        }
        double root = (value + 1.0) / 2.0; // never below the true root
        for (int step = 0; step < 40; step++)
        {
            root = (root + value / root) / 2.0;
        }
        return root;
    }

    /// <summary>The straight-line distance between every two of the cities 0..cities-1, worked out once.</summary>
    public static double[][] Distances(TracedPlane plane, int cities)
    {
        var table = new double[cities][];
        for (int a = 0; a < cities; a++)
        {
            table[a] = new double[cities];
            for (int b = 0; b < cities; b++)
            {
                double dx = plane.X(b) - plane.X(a);
                double dy = plane.Y(b) - plane.Y(a);
                table[a][b] = SquareRoot(dx * dx + dy * dy);
            }
        }
        return table;
    }

    /// <summary>The length of the closed tour: every leg, and the leg from the last city back to the first.</summary>
    public static double TourLength(List<int> tour, double[][] distance)
    {
        double total = 0.0;
        for (int i = 0; i < tour.Count; i++)
        {
            total += distance[tour[i]][tour[(i + 1) % tour.Count]];
        }
        return total;
    }

    /// <summary>The two ends of the leg from a to b, for drawing it.</summary>
    private static (double X, double Y)[] Edge(TracedPlane plane, int a, int b) =>
        [(plane.X(a), plane.Y(a)), (plane.X(b), plane.Y(b))];

    /// <summary>Where the cities of the tour are, in the order they are visited.</summary>
    private static IEnumerable<(double X, double Y)> Route(TracedPlane plane, List<int> tour) =>
        tour.Select(city => (plane.X(city), plane.Y(city)));

    /// <summary>Add the tour's length after this many exchanges to the chart.</summary>
    private static void Record(TracedPlot chart, Tracer t, int exchanges, double length)
    {
        chart.Add("length", exchanges, length);
        t.Set("tour length", length);
    }

    /// <summary>Shorten the tour in place until no exchange of two edges shortens it further.</summary>
    public static void Improve(TracedPlane plane, TracedPlot chart, Tracer t, List<int> tour, double[][] distance)
    {
        int n = tour.Count;
        int exchanges = 0;
        Record(chart, t, exchanges, TourLength(tour, distance));
        int sweep = 0;
        bool improved = true;
        while (improved)
        {
            improved = false;
            sweep++;
            t.Set("sweep", sweep);
            for (int i = 0; i < n - 2; i++)
            {
                plane.Path("first edge", Edge(plane, tour[i], tour[i + 1]), state: "active");
                for (int j = i + 2; j < n; j++)
                {
                    if (i == 0 && j == n - 1)
                    {
                        continue; // these two edges meet at the first city: there is nothing to exchange
                    }
                    int a = tour[i];
                    int b = tour[i + 1];
                    int c = tour[j];
                    int d = tour[(j + 1) % n];
                    plane.Path("second edge", Edge(plane, c, d), state: "active");
                    // Replace the edges a-b and c-d by a-c and b-d: is that shorter?
                    double saving = distance[a][b] + distance[c][d] - (distance[a][c] + distance[b][d]);
                    if (saving > Margin)
                    {
                        // The exchange reverses the part of the tour from b to c.
                        tour.Reverse(i + 1, j - i);
                        improved = true;
                        exchanges++;
                        plane.Path("tour", Route(plane, tour), closed: true);
                        plane.Path("first edge", Edge(plane, a, c), state: "active");
                        plane.Path("second edge", Edge(plane, b, d), state: "active");
                        Record(chart, t, exchanges, TourLength(tour, distance));
                    }
                }
            }
        }
        t.Note("A whole sweep found no exchange that shortens the tour: it is 2-optimal");
        plane.Path("first edge", []);
        plane.Path("second edge", []);
        plane.Path("tour", Route(plane, tour), closed: true, state: "done");
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("plane", input.GetProperty("plane"));
        var tour = new List<int>(); // in the order given
        foreach (JsonElement city in input.GetProperty("cities").EnumerateArray())
        {
            tour.Add(plane.Add(city[0].GetDouble(), city[1].GetDouble(), Name(tour.Count)));
        }
        plane.Path("tour", Route(plane, tour), closed: true);
        TracedPlot chart = t.Plot("tour length", ["length"], "exchanges", "length");
        Improve(plane, chart, t, tour, Distances(plane, tour.Count));
    }
}

// Spectral clustering: split a similarity graph in two by the signs of its Fiedler vector.
//
// Join every point to its k nearest neighbours. The graph Laplacian L = D - W (degrees on the diagonal, minus
// one for every edge) measures how much a labelling of the nodes changes across edges: x . L x is the sum of
// (x_i - x_j)^2 over the edges. The constant vector scores 0. The unit vector at right angles to it with the
// smallest score, the Fiedler vector, changes as little as possible along edges, so it is high on one tightly
// linked part of the graph and low on the other, and its signs cut the graph where few edges cross. Power
// iteration finds it: multiplying by c I - L, with c at least the largest eigenvalue of L, makes it the
// direction that grows fastest once the constant direction is taken out at every step.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class SpectralClustering
{
    /// <summary>
    /// Edges (i, j), i &lt; j, wherever j is among the k nearest points of i or i among those of j. Ties in
    /// distance go to the point that comes first.
    /// </summary>
    public static List<(int U, int V)> NearestNeighbourEdges(List<(double X, double Y)> points, int k)
    {
        int n = points.Count;
        var linked = new bool[n, n];
        for (int i = 0; i < n; i++)
        {
            var order = new List<(double Distance, int Point)>();
            for (int j = 0; j < n; j++)
            {
                if (j != i)
                {
                    double dx = points[i].X - points[j].X;
                    double dy = points[i].Y - points[j].Y;
                    order.Add((dx * dx + dy * dy, j));
                }
            }
            order.Sort();
            foreach ((_, int j) in order.Take(k))
            {
                linked[i, j] = true;
                linked[j, i] = true;
            }
        }
        var edges = new List<(int U, int V)>();
        for (int i = 0; i < n; i++)
        {
            for (int j = i + 1; j < n; j++)
            {
                if (linked[i, j])
                {
                    edges.Add((i, j));
                }
            }
        }
        return edges;
    }

    /// <summary>Take out the constant direction (subtract the mean) and scale to length 1.</summary>
    private static void DeflateAndNormalise(double[] v)
    {
        double mean = 0.0;
        foreach (double x in v)
        {
            mean += x;
        }
        mean /= v.Length;
        double length = 0.0;
        for (int i = 0; i < v.Length; i++)
        {
            v[i] -= mean;
            length += v[i] * v[i];
        }
        length = Math.Sqrt(length);
        if (length > 0.0)
        {
            for (int i = 0; i < v.Length; i++)
            {
                v[i] /= length;
            }
        }
    }

    /// <summary>v . L v for a unit vector v: the sum of (v_i - v_j)^2 over the edges, the cut this labelling makes.</summary>
    public static double Rayleigh(double[] v, List<(int U, int V)> edges)
    {
        double total = 0.0;
        foreach ((int i, int j) in edges)
        {
            double d = v[i] - v[j];
            total += d * d;
        }
        return total;
    }

    private static void Show(TracedGraph graph, TracedPlot chart, Tracer t, double[] v, List<(int U, int V)> edges, int iteration)
    {
        t.Set("iteration", iteration);
        for (int i = 0; i < v.Length; i++)
        {
            graph.SetValue(i, v[i]);
        }
        double estimate = Rayleigh(v, edges);
        t.Set("v . L v", estimate);
        chart.Add("v . L v", iteration, estimate);
    }

    /// <summary>
    /// Power iteration with c I - L, keeping the vector at right angles to the constant vector. The first
    /// <paramref name="shown"/> multiplications are shown, then one in <paramref name="every"/>, and the last.
    /// </summary>
    public static double[] FiedlerVector(
        TracedGraph graph, TracedPlot chart, Tracer t, ulong seed, int maxIterations, int shown, int every, double tolerance)
    {
        int n = graph.Size;
        var edges = graph.Edges.Select(e => (e.U, e.V)).ToList();
        var neighbours = Enumerable.Range(0, n).Select(_ => new List<int>()).ToList();
        foreach ((int u, int w) in edges)
        {
            neighbours[u].Add(w);
            neighbours[w].Add(u);
        }
        double shift = 0.0; // c = twice the largest degree: no eigenvalue of L is larger
        for (int i = 0; i < n; i++)
        {
            shift = Math.Max(shift, 2.0 * neighbours[i].Count);
        }
        t.Set("c", shift);
        var prng = new Prng(seed);
        var v = new double[n];
        for (int i = 0; i < n; i++)
        {
            v[i] = 2.0 * prng.NextDouble() - 1.0;
        }
        DeflateAndNormalise(v);
        Show(graph, chart, t, v, edges, 0);
        int iteration = 0;
        while (iteration < maxIterations)
        {
            iteration++;
            var next = new double[n];
            for (int i = 0; i < n; i++)
            {
                double total = (shift - neighbours[i].Count) * v[i]; // (c I - L) v, one row at a time
                foreach (int j in neighbours[i])
                {
                    total += v[j];
                }
                next[i] = total;
            }
            DeflateAndNormalise(next);
            double change = 0.0;
            for (int i = 0; i < n; i++)
            {
                change += (next[i] - v[i]) * (next[i] - v[i]);
            }
            v = next;
            bool settled = change < tolerance * tolerance;
            if (iteration <= shown || iteration % every == 0 || settled || iteration == maxIterations)
            {
                Show(graph, chart, t, v, edges, iteration);
            }
            if (settled)
            {
                break;
            }
            if (iteration == shown && shown < maxIterations)
            {
                t.Note($"Skipping ahead: showing one multiplication in {every}");
            }
        }
        return v;
    }

    /// <summary>Cluster 1 where the Fiedler vector is at least 0, cluster 2 where it is negative; mark the edges cut.</summary>
    public static int[] Split(TracedGraph graph, Tracer t, double[] v)
    {
        int[] side = v.Select(x => x >= 0.0 ? 0 : 1).ToArray();
        for (int i = 0; i < v.Length; i++)
        {
            graph.MarkNode(i, side[i] == 0 ? "visited" : "done");
        }
        int cut = 0;
        foreach ((int u, int w, _) in graph.Edges)
        {
            if (side[u] != side[w])
            {
                graph.MarkEdge(u, w, "rejected");
                cut++;
            }
        }
        t.Set("edges cut", cut);
        return side;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("visited", "Cluster 1");
        t.Legend("done", "Cluster 2");
        t.Legend("rejected", "Cut");
        JsonElement box = input.GetProperty("plane");
        var points = input.GetProperty("points").EnumerateArray().Select(p => (p[0].GetDouble(), p[1].GetDouble())).ToList();
        List<(int U, int V)> edges = NearestNeighbourEdges(points, input.GetProperty("k").GetInt32());
        double xMin = box.GetProperty("x_min").GetDouble();
        double yMax = box.GetProperty("y_max").GetDouble();
        double width = box.GetProperty("x_max").GetDouble() - xMin;
        double height = yMax - box.GetProperty("y_min").GetDouble();
        var nodes = points.Select((p, i) => new
        {
            label = ((char)('A' + i)).ToString(),
            x = (p.Item1 - xMin) / width,
            y = (yMax - p.Item2) / height,
        }).ToArray();
        TracedGraph graph = t.Graph("neighbours", JsonSerializer.SerializeToElement(new
        {
            directed = false,
            nodes,
            edges = edges.Select(e => new[] { e.U, e.V }).ToArray(),
        }));
        TracedPlot chart = t.Plot("cut size", ["v . L v"], "iteration", "v . L v");
        double[] v = FiedlerVector(graph, chart, t, input.GetProperty("seed").GetUInt64(), input.GetProperty("max_iterations").GetInt32(),
            input.GetProperty("shown").GetInt32(), input.GetProperty("every").GetInt32(), input.GetProperty("tolerance").GetDouble());
        Split(graph, t, v);
    }
}

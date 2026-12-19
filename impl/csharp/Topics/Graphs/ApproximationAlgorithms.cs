// Three approximation algorithms with proven guarantees, each compared with the exact optimum found by brute
// force: vertex cover from a maximal matching (at most twice optimal), greedy set cover (within a factor
// H(largest set) of optimal) and Christofides' tour for metric travelling salesman (at most 1.5 times optimal).
using System.Numerics;
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class ApproximationAlgorithms
{
    /// <summary>The number to two decimal places without trailing zeros, written the same way in every language.</summary>
    public static string Decimal(double value)
    {
        long hundredths = (long)Math.Floor(Math.Abs(value) * 100.0 + 0.5);
        string text = (hundredths / 100).ToString();
        if (hundredths % 100 != 0)
        {
            text += "." + (hundredths % 100 / 10);
            if (hundredths % 10 != 0)
            {
                text += hundredths % 10;
            }
        }
        return value < 0.0 && hundredths > 0 ? "-" + text : text;
    }

    private static string Names(IEnumerable<string> labels) => string.Join(", ", labels);

    // -- Vertex cover ---------------------------------------------------------------------------------

    /// <summary>Walk the edges; whenever neither end of an edge is covered yet, take both ends. Returns the cover.</summary>
    public static List<int> MatchingCover(TracedGraph g, Tracer t)
    {
        bool[] covered = new bool[g.Size];
        var cover = new List<int>();
        foreach (var (u, v, _) in g.Edges)
        {
            g.Inspect(u, v);
            if (!covered[u] && !covered[v])
            {
                covered[u] = true;
                covered[v] = true;
                cover.Add(u);
                cover.Add(v);
                g.MarkEdge(u, v, "path"); // no other taken edge shares an end with this one
                g.MarkNode(u, "done");
                g.MarkNode(v, "done");
                t.Set("cover", cover.Count);
            }
            else
            {
                g.MarkEdge(u, v, "visited"); // already covered by an end taken earlier
            }
        }
        return cover;
    }

    /// <summary>The smallest set of nodes touching every edge, by trying every set in order of size.</summary>
    public static List<int> SmallestCover(int n, IReadOnlyList<(int U, int V, double Weight)> edges)
    {
        var best = Enumerable.Range(0, n).ToList();
        for (int mask = 0; mask < 1 << n; mask++)
        {
            if (BitOperations.PopCount((uint)mask) < best.Count &&
                edges.All(e => ((mask >> e.U) & 1) == 1 || ((mask >> e.V) & 1) == 1))
            {
                best = Enumerable.Range(0, n).Where(u => ((mask >> u) & 1) == 1).ToList();
            }
        }
        return best;
    }

    private static void VertexCover(JsonElement input, Tracer t)
    {
        t.Legend("path", "Taken edge");
        t.Legend("done", "In the cover");
        t.Legend("visited", "Already covered");
        t.Legend("target", "In a smallest cover");
        TracedGraph g = t.Graph("g", input.GetProperty("graph"));
        t.Note("Take any edge with neither end covered, and put both its ends in the cover");
        List<int> cover = MatchingCover(g, t);
        int taken = cover.Count / 2;
        t.Note($"The {taken} taken edges share no ends, so any cover needs a different node for each of them: at least " +
               $"{taken} nodes. This cover has {cover.Count}, so it is at most twice the smallest");
        List<int> best = SmallestCover(g.Size, g.Edges);
        foreach (int u in best)
        {
            g.MarkNode(u, "target");
        }
        t.Set("smallest cover", best.Count);
        t.Note($"Trying every set of nodes finds a smallest cover: {Names(best.Select(g.Label))}, {best.Count} nodes. " +
               $"The ratio is {Decimal((double)cover.Count / best.Count)}");
    }

    // -- Set cover ------------------------------------------------------------------------------------

    /// <summary>Repeatedly take the set that covers the most elements not yet covered. Returns the sets taken.</summary>
    public static List<int> GreedySetCover(TracedGrid table, List<List<int>> members, int elements, Tracer t)
    {
        int count = members.Count;
        int newCol = elements; // the column that counts each set's uncovered elements
        bool[] covered = new bool[elements];
        bool[] taken = new bool[count];
        var chosen = new List<int>();
        int remaining = elements;
        while (remaining > 0)
        {
            int best = -1;
            int bestGain = 0;
            for (int s = 0; s < count; s++)
            {
                if (taken[s])
                {
                    continue;
                }
                int gain = 0;
                foreach (int e in members[s])
                {
                    if (!covered[e])
                    {
                        gain++;
                    }
                }
                table.Set(s, newCol, gain);
                if (gain > bestGain)
                {
                    best = s;
                    bestGain = gain;
                }
            }
            taken[best] = true;
            chosen.Add(best);
            table.Mark(best, newCol, "target");
            foreach (int e in members[best])
            {
                table.Mark(best, e, "path");
                if (!covered[e])
                {
                    covered[e] = true;
                    remaining--;
                    for (int s = 0; s < count; s++)
                    {
                        if (s != best && members[s].Contains(e))
                        {
                            table.Mark(s, e, "rejected"); // covered now: it no longer counts for this set
                        }
                    }
                }
            }
            t.Set("sets taken", chosen.Count);
            t.Set("uncovered", remaining);
        }
        return chosen;
    }

    /// <summary>The fewest sets whose union is everything, by trying every choice of sets.</summary>
    public static List<int> SmallestSetCover(List<List<int>> members, int elements)
    {
        int count = members.Count;
        var best = Enumerable.Range(0, count).ToList();
        for (int mask = 0; mask < 1 << count; mask++)
        {
            if (BitOperations.PopCount((uint)mask) >= best.Count)
            {
                continue;
            }
            var covered = new HashSet<int>();
            for (int s = 0; s < count; s++)
            {
                if (((mask >> s) & 1) == 1)
                {
                    covered.UnionWith(members[s]);
                }
            }
            if (covered.Count == elements)
            {
                best = Enumerable.Range(0, count).Where(s => ((mask >> s) & 1) == 1).ToList();
            }
        }
        return best;
    }

    private static void SetCover(JsonElement input, Tracer t)
    {
        t.Legend("target", "Taken");
        t.Legend("path", "Covered by a taken set");
        t.Legend("rejected", "Already covered");
        int elements = input.GetProperty("elements").GetInt32();
        var sets = input.GetProperty("sets").EnumerateArray().ToList();
        var labels = sets.Select(s => s.GetProperty("name").GetString()!).ToList();
        var members = sets.Select(s => s.GetProperty("items").EnumerateArray().Select(e => e.GetInt32() - 1).ToList()).ToList();
        var columns = Enumerable.Range(1, elements).Select(e => e.ToString()).Append("new").ToList();
        TracedGrid table = t.Table("sets", labels, columns);
        for (int s = 0; s < members.Count; s++)
        {
            foreach (int e in members[s])
            {
                table.Set(s, e, 1);
            }
        }
        t.Note("Each round, count the uncovered elements in every set and take the set with the most");
        List<int> chosen = GreedySetCover(table, members, elements, t);
        List<int> best = SmallestSetCover(members, elements);
        int largest = members.Max(m => m.Count);
        double bound = 0.0;
        for (int k = 1; k <= largest; k++)
        {
            bound += 1.0 / k;
        }
        t.Set("smallest cover", best.Count);
        t.Note($"Greedy took {chosen.Count} sets: {Names(chosen.Select(s => labels[s]))}. Trying every choice finds " +
               $"{best.Count}: {Names(best.Select(s => labels[s]))}. The guarantee is a factor of at most " +
               $"1 + 1/2 + ... + 1/{largest} = {Decimal(bound)}");
    }

    // -- Christofides ---------------------------------------------------------------------------------

    /// <summary>City-block distance: a metric, so every detour is at least as long as the direct route.</summary>
    public static int Distance(int[][] points, int a, int b) =>
        Math.Abs(points[a][0] - points[b][0]) + Math.Abs(points[a][1] - points[b][1]);

    /// <summary>Prim's minimum spanning tree from point 0, as (parent, child) pairs in the order they join.</summary>
    public static List<(int A, int B)> SpanningTree(int[][] points)
    {
        int n = points.Length;
        bool[] joined = new bool[n];
        int[] key = Enumerable.Repeat(-1, n).ToArray(); // the shortest link from the tree to each point, or -1
        int[] parent = Enumerable.Repeat(-1, n).ToArray();
        key[0] = 0;
        var order = new List<(int A, int B)>();
        for (int step = 0; step < n; step++)
        {
            int u = -1;
            for (int v = 0; v < n; v++)
            {
                if (!joined[v] && key[v] >= 0 && (u == -1 || key[v] < key[u]))
                {
                    u = v;
                }
            }
            joined[u] = true;
            if (parent[u] >= 0)
            {
                order.Add((parent[u], u));
            }
            for (int v = 0; v < n; v++)
            {
                int d = Distance(points, u, v);
                if (!joined[v] && (key[v] < 0 || d < key[v]))
                {
                    key[v] = d;
                    parent[v] = u;
                }
            }
        }
        return order;
    }

    /// <summary>The pairing of the odd points with the least total distance, by trying every pairing.</summary>
    public static List<(int A, int B)> BestMatching(int[][] points, List<int> odd)
    {
        if (odd.Count == 0)
        {
            return [];
        }
        int first = odd[0];
        var best = new List<(int A, int B)>();
        int bestLength = -1;
        for (int k = 1; k < odd.Count; k++)
        {
            var others = odd.Where((_, i) => i != 0 && i != k).ToList();
            var rest = BestMatching(points, others);
            int length = Distance(points, first, odd[k]) + rest.Sum(pair => Distance(points, pair.A, pair.B));
            if (bestLength == -1 || length < bestLength)
            {
                bestLength = length;
                best = [(first, odd[k]), .. rest];
            }
        }
        return best;
    }

    /// <summary>Hierholzer's algorithm: a closed walk from point 0 that uses every link exactly once.</summary>
    public static List<int> EulerCircuit(int n, List<(int A, int B)> links)
    {
        var around = Enumerable.Range(0, n).Select(_ => new List<int>()).ToArray(); // the links at each point, by number
        for (int k = 0; k < links.Count; k++)
        {
            around[links[k].A].Add(k);
            around[links[k].B].Add(k);
        }
        bool[] used = new bool[links.Count];
        int[] nextLink = new int[n];
        var stack = new List<int> { 0 };
        var circuit = new List<int>();
        while (stack.Count > 0)
        {
            int u = stack[^1];
            while (nextLink[u] < around[u].Count && used[around[u][nextLink[u]]])
            {
                nextLink[u]++;
            }
            if (nextLink[u] == around[u].Count)
            {
                circuit.Add(u);
                stack.RemoveAt(stack.Count - 1);
            }
            else
            {
                int k = around[u][nextLink[u]];
                used[k] = true;
                stack.Add(links[k].A == u ? links[k].B : links[k].A);
            }
        }
        circuit.Reverse();
        return circuit;
    }

    public static int TourLength(int[][] points, List<int> tour)
    {
        int length = 0;
        for (int i = 0; i < tour.Count; i++)
        {
            length += Distance(points, tour[i], tour[(i + 1) % tour.Count]);
        }
        return length;
    }

    /// <summary>The length of the shortest tour, by trying every order of the points after the first.</summary>
    public static int ShortestTour(int[][] points)
    {
        int[] order = Enumerable.Range(1, points.Length - 1).ToArray();
        int best = -1;
        void Permute(int k)
        {
            if (k == order.Length)
            {
                int length = TourLength(points, [0, .. order]);
                if (best == -1 || length < best)
                {
                    best = length;
                }
                return;
            }
            for (int i = k; i < order.Length; i++)
            {
                (order[k], order[i]) = (order[i], order[k]);
                Permute(k + 1);
                (order[k], order[i]) = (order[i], order[k]);
            }
        }
        Permute(0);
        return best;
    }

    private static bool Contains(List<(int A, int B)> pairs, int a, int b) =>
        pairs.Any(p => (p.A == a && p.B == b) || (p.A == b && p.B == a));

    private static void Christofides(JsonElement input, Tracer t)
    {
        t.Legend("tree", "Spanning tree");
        t.Legend("frontier", "Odd degree");
        t.Legend("path", "Matching");
        t.Legend("done", "Tour");
        int[][] points = input.GetProperty("points").EnumerateArray()
            .Select(p => p.EnumerateArray().Select(c => c.GetInt32()).ToArray()).ToArray();
        int n = points.Length;
        int size = input.GetProperty("size").GetInt32();
        TracedGraph g = t.EmptyGraph("g", false);
        for (int p = 0; p < n; p++)
        {
            g.AddNode(((char)('A' + p)).ToString(), 0.05 + 0.9 * points[p][0] / size, 0.05 + 0.9 * points[p][1] / size);
        }
        t.Note("Distances are city-block distances, which obey the triangle inequality. Step 1: a minimum spanning tree");
        var tree = SpanningTree(points);
        int treeWeight = 0;
        int[] degree = new int[n];
        foreach (var (a, b) in tree)
        {
            g.AddEdge(a, b, Distance(points, a, b));
            g.MarkEdge(a, b, "tree");
            treeWeight += Distance(points, a, b);
            degree[a]++;
            degree[b]++;
        }
        t.Set("tree", treeWeight);
        var odd = Enumerable.Range(0, n).Where(p => degree[p] % 2 == 1).ToList();
        foreach (int p in odd)
        {
            g.MarkNode(p, "frontier");
        }
        t.Note($"Step 2: {odd.Count} points have odd degree. Pair them up as cheaply as possible (tried every pairing)");
        var matching = BestMatching(points, odd);
        int matchingWeight = 0;
        var doubled = new List<(int A, int B)>(); // tree edges that the matching uses a second time
        foreach (var (a, b) in matching)
        {
            int d = Distance(points, a, b);
            matchingWeight += d;
            if (Contains(tree, a, b))
            {
                g.LabelEdge(a, b, $"{d} x2"); // the tree edge is used twice
                doubled.Add((a, b));
            }
            else
            {
                g.AddEdge(a, b, d);
                g.MarkEdge(a, b, "path");
            }
        }
        t.Set("matching", matchingWeight);
        List<(int A, int B)> links = [.. tree, .. matching];
        List<int> circuit = EulerCircuit(n, links);
        TracedSymbolList walk = t.SymbolList("Euler tour");
        t.Note("Step 3: now every point has even degree, so one closed walk uses every edge once");
        foreach (int p in circuit)
        {
            walk.Append(g.Label(p));
        }
        t.Note("Step 4: follow the walk, skipping points already visited. By the triangle inequality a shortcut is never longer");
        TracedSymbolList tourList = t.SymbolList("tour");
        bool[] seen = new bool[n];
        var tour = new List<int>();
        foreach (int p in circuit.Take(circuit.Count - 1))
        {
            if (!seen[p])
            {
                seen[p] = true;
                tour.Add(p);
                tourList.Append(g.Label(p));
                g.MarkNode(p, "done");
            }
        }
        bool[,] inTour = new bool[n, n];
        for (int i = 0; i < n; i++)
        {
            int a = tour[i], b = tour[(i + 1) % n];
            inTour[a, b] = true;
            inTour[b, a] = true;
        }
        foreach (var (a, b, _) in g.Edges.ToList())
        {
            if (inTour[a, b])
            {
                inTour[a, b] = false; // drawn already
                inTour[b, a] = false;
                g.MarkEdge(a, b, "done");
                if (Contains(doubled, a, b))
                {
                    g.LabelEdge(a, b, null);
                }
            }
            else
            {
                g.RemoveEdge(a, b);
            }
        }
        for (int i = 0; i < n; i++)
        {
            int a = tour[i], b = tour[(i + 1) % n];
            if (inTour[a, b])
            {
                inTour[a, b] = false;
                inTour[b, a] = false;
                g.AddEdge(a, b, Distance(points, a, b));
                g.MarkEdge(a, b, "done");
            }
        }
        int length = TourLength(points, tour);
        t.Set("tour", length);
        int best = ShortestTour(points);
        t.Set("shortest tour", best);
        t.Note($"The tree weighs at most the shortest tour ({best}), the matching at most half of it, so the tour, {length}, is " +
               $"at most 1.5 times the shortest. Trying every order: ratio {Decimal((double)length / best)}");
    }

    public static void Run(JsonElement input, Tracer t)
    {
        string problem = input.GetProperty("problem").GetString()!;
        if (problem == "vertex cover")
        {
            VertexCover(input, t);
        }
        else if (problem == "set cover")
        {
            SetCover(input, t);
        }
        else
        {
            Christofides(input, t);
        }
    }
}

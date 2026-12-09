// Graph representations: one edge list stored as an adjacency matrix and as adjacency lists.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class GraphRepresentations
{
    /// <summary>One row and one column per node: matrix[u][v] is 1 when there is an edge from u to v.</summary>
    public static TracedGrid BuildMatrix(TracedGraph g, Tracer t)
    {
        int n = g.Size;
        var labels = new List<string>();
        for (int u = 0; u < n; u++)
        {
            labels.Add(g.Label(u));
        }
        TracedGrid matrix = t.Table("matrix", labels, labels);
        for (int u = 0; u < n; u++)
        {
            for (int v = 0; v < n; v++)
            {
                matrix.Set(u, v, 0); // every pair of nodes gets a cell, edge or no edge
            }
        }
        return matrix;
    }

    /// <summary>One list per node, empty to begin with: lists[u] will hold the neighbours of u.</summary>
    public static TracedBuckets BuildLists(TracedGraph g, Tracer t) => t.Buckets("lists", g.Size);

    /// <summary>Record the edge from u to v in both structures. An undirected edge is recorded both ways.</summary>
    public static void AddEdge(TracedGrid matrix, TracedBuckets lists, int u, int v, bool directed)
    {
        matrix.Set(u, v, 1);
        lists.Put(u, v);
        if (!directed)
        {
            matrix.Set(v, u, 1);
            lists.Put(v, u);
        }
    }

    /// <summary>Is there an edge from u to v? One cell answers it.</summary>
    public static bool MatrixHasEdge(TracedGrid matrix, int u, int v) => matrix.Get(u, v) == 1;

    /// <summary>Where v is in the list of u, or -1 if there is no edge from u to v. Scans the list.</summary>
    public static int ListPosition(TracedBuckets lists, int u, int v)
    {
        lists.Probe(u);
        for (int i = 0; i < lists.Size(u); i++)
        {
            if (lists.Key(u, i) == v)
            {
                return i;
            }
        }
        return -1;
    }

    /// <summary>The neighbours of u: every column of row u has to be read.</summary>
    public static List<int> MatrixNeighbours(TracedGrid matrix, int u)
    {
        var neighbours = new List<int>();
        for (int v = 0; v < matrix.Cols; v++)
        {
            if (matrix.Get(u, v) == 1)
            {
                neighbours.Add(v);
            }
        }
        return neighbours;
    }

    /// <summary>The neighbours of u: its list is the answer.</summary>
    public static List<int> ListNeighbours(TracedBuckets lists, int u)
    {
        lists.Probe(u);
        var neighbours = new List<int>();
        for (int i = 0; i < lists.Size(u); i++)
        {
            neighbours.Add(lists.Key(u, i));
        }
        return neighbours;
    }

    /// <summary>The labels of some nodes as one piece of text, for display.</summary>
    private static string Names(TracedGraph g, List<int> nodes) =>
        nodes.Count == 0 ? "none" : string.Join(" ", nodes.Select(g.Label));

    /// <summary>Answer "is there an edge from u to v?" with each structure and show what each one read.</summary>
    public static bool AskEdge(TracedGraph g, TracedGrid matrix, TracedBuckets lists, Tracer t, int u, int v)
    {
        t.Set("question", $"edge {g.Label(u)} to {g.Label(v)}?");
        g.MarkNode(u, "active");
        g.MarkNode(v, "target");
        bool found = MatrixHasEdge(matrix, u, v);
        t.Set("matrix cells read", 1);
        int position = ListPosition(lists, u, v);
        t.Set("list entries read", position != -1 ? position + 1 : lists.Size(u));
        t.Set("answer", found ? "yes" : "no");
        g.MarkNode(u, "idle");
        g.MarkNode(v, "idle");
        return found;
    }

    /// <summary>Answer "who are the neighbours of u?" with each structure and show what each one read.</summary>
    public static List<int> AskNeighbours(TracedGraph g, TracedGrid matrix, TracedBuckets lists, Tracer t, int u)
    {
        t.Set("question", $"neighbours of {g.Label(u)}?");
        g.MarkNode(u, "active");
        List<int> fromMatrix = MatrixNeighbours(matrix, u);
        t.Set("matrix cells read", matrix.Cols);
        List<int> fromLists = ListNeighbours(lists, u);
        t.Set("list entries read", fromLists.Count);
        foreach (int v in fromLists)
        {
            g.MarkNode(v, "frontier");
        }
        t.Set("answer", Names(g, fromLists));
        foreach (int v in fromLists)
        {
            g.MarkNode(v, "idle");
        }
        g.MarkNode(u, "idle");
        return fromMatrix;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGraph g = t.Graph("g", input.GetProperty("graph"));
        TracedGrid matrix = BuildMatrix(g, t);
        TracedBuckets lists = BuildLists(g, t);
        foreach (var (u, v, _) in g.Edges)
        {
            g.MarkEdge(u, v, "done");
            AddEdge(matrix, lists, u, v, g.Directed);
        }
        foreach (JsonElement query in input.GetProperty("edge_queries").EnumerateArray())
        {
            AskEdge(g, matrix, lists, t, query[0].GetInt32(), query[1].GetInt32());
        }
        foreach (JsonElement query in input.GetProperty("neighbour_queries").EnumerateArray())
        {
            AskNeighbours(g, matrix, lists, t, query.GetInt32());
        }
    }
}

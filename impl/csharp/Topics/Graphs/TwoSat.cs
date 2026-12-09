// 2-SAT: decide whether clauses of two literals can all hold at once, from the strongly connected components of the implication graph.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class TwoSat
{
    /// <summary>Literal +i (variable i is true) is node 2(i - 1); literal -i (it is false) is the node after it.</summary>
    private static int Node(int literal) => 2 * (Math.Abs(literal) - 1) + (literal < 0 ? 1 : 0);

    /// <summary>The edges of the implication graph: a clause (a or b) means "not a implies b" and "not b implies a".</summary>
    public static List<int[]> Implications(JsonElement clauses)
    {
        var edges = new List<int[]>();
        foreach (JsonElement clause in clauses.EnumerateArray())
        {
            int a = clause[0].GetInt32();
            int b = clause[1].GetInt32();
            edges.Add([Node(-a), Node(b)]);
            if (a != b)
            {
                edges.Add([Node(-b), Node(a)]);
            }
        }
        return edges;
    }

    /// <summary>
    /// Return a value for each variable that makes every clause true, or null if there is none.
    /// Node 2i of g is variable i, node 2i + 1 its negation, and every edge is an implication.
    /// </summary>
    public static List<bool>? Satisfy(TracedGraph g, Tracer t)
    {
        int[] component = StronglyConnectedComponents(g, t);
        var values = new List<bool>();
        for (int i = 0; i < g.Size / 2; i++)
        {
            int x = 2 * i, notX = 2 * i + 1;
            if (component[x] == component[notX])
            {
                g.MarkNode(x, "rejected");
                g.MarkNode(notX, "rejected");
                t.Note($"{g.Label(x)} and {g.Label(notX)} are in one component, so each implies the other: no values work");
                return null;
            }
            // Components are numbered in topological order. Make true the literal whose component comes later:
            // nothing it leads to can lead back to its negation.
            bool value = component[x] > component[notX];
            g.MarkNode(value ? x : notX, "path");
            g.MarkNode(value ? notX : x, "rejected");
            t.Set(g.Label(x), value ? "true" : "false");
            values.Add(value);
        }
        return values;
    }

    /// <summary>Kosaraju's algorithm. Returns each node's component, numbered from 1 in topological order.</summary>
    private static int[] StronglyConnectedComponents(TracedGraph g, Tracer t)
    {
        var incoming = new List<int>[g.Size]; // the graph with every edge reversed
        for (int u = 0; u < g.Size; u++)
        {
            incoming[u] = [];
        }
        foreach (var edge in g.Edges)
        {
            incoming[edge.V].Add(edge.U);
        }
        TracedStack finished = t.Stack("finished", of: "g");

        t.Set("pass", 1);
        bool[] visited = new bool[g.Size];
        for (int start = 0; start < g.Size; start++)
        {
            if (!visited[start])
            {
                Explore(g, t, start, visited, finished);
            }
        }

        t.Set("pass", 2);
        int[] component = new int[g.Size]; // 0 means not assigned yet
        int count = 0;
        while (!finished.IsEmpty)
        {
            int root = finished.Pop();
            if (component[root] == 0)
            {
                count++;
                t.Set("components", count);
                Collect(g, t, root, count, incoming, component);
            }
        }
        return component;
    }

    /// <summary>First pass: depth-first search that stacks each node at the moment it finishes.</summary>
    private static void Explore(TracedGraph g, Tracer t, int u, bool[] visited, TracedStack finished)
    {
        t.Enter("explore", [("node", g.Label(u))]);
        visited[u] = true;
        g.MarkNode(u, "active");
        foreach (int v in g.Neighbors(u))
        {
            if (!visited[v])
            {
                Explore(g, t, v, visited, finished);
            }
        }
        g.MarkNode(u, "visited");
        finished.Push(u);
        t.Exit();
    }

    /// <summary>Second pass: walk edges backwards from u, gathering every unassigned node that can reach it.</summary>
    private static void Collect(TracedGraph g, Tracer t, int u, int number, List<int>[] incoming, int[] component)
    {
        t.Enter("collect", [("node", g.Label(u))]);
        component[u] = number;
        g.SetValue(u, number);
        g.MarkNode(u, "done");
        foreach (int p in incoming[u])
        {
            g.Inspect(p, u);
            if (component[p] == 0)
            {
                g.MarkEdge(p, u, "tree");
                Collect(g, t, p, number, incoming, component);
            }
        }
        t.Exit();
    }

    /// <summary>The clauses written out, such as "(x1 ∨ ¬x2) ∧ (x2 ∨ x3)".</summary>
    private static string Formula(JsonElement literals, JsonElement clauses) =>
        string.Join(" ∧ ", clauses.EnumerateArray().Select(clause =>
            $"({Label(literals, clause[0].GetInt32())} ∨ {Label(literals, clause[1].GetInt32())})"));

    private static string Label(JsonElement literals, int literal) => literals[Node(literal)].GetProperty("label").GetString()!;

    public static void Run(JsonElement input, Tracer t)
    {
        JsonElement literals = input.GetProperty("literals"), clauses = input.GetProperty("clauses");
        t.Set("formula", Formula(literals, clauses));
        JsonElement spec = JsonSerializer.SerializeToElement(new { directed = true, nodes = literals, edges = Implications(clauses) });
        Satisfy(t.Graph("g", spec), t);
    }
}

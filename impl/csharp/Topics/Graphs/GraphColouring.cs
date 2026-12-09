// Graph colouring: give each node the smallest colour no neighbour has, and see how much the order matters.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class GraphColouring
{
    /// <summary>
    /// Colour the nodes one at a time in the given order. Colours are numbered from 1.
    /// Returns the colour of each node. `name` labels the order on screen.
    /// </summary>
    public static int[] GreedyColouring(TracedGraph g, Tracer t, IReadOnlyList<int> order, string name)
    {
        int[] colour = new int[g.Size]; // 0: not coloured yet
        int used = 0;
        // takenBy[c] == u means a neighbour of u has colour c. One array serves every node without being cleared.
        int[] takenBy = new int[g.Size + 2];
        Array.Fill(takenBy, -1);
        TracedList coloured = t.List(name, of: "g");
        foreach (int u in order)
        {
            g.MarkNode(u, "active");
            foreach (int v in g.Neighbors(u))
            {
                takenBy[colour[v]] = u;
            }
            int c = 1;
            while (takenBy[c] == u)
            {
                c++;
            }
            colour[u] = c;
            g.SetValue(u, c);
            g.MarkNode(u, "done");
            coloured.Append(u);
            if (c > used)
            {
                used = c;
                t.Set($"colours, {name}", used);
            }
        }
        return colour;
    }

    /// <summary>The nodes sorted by how many neighbours they have, most first. Ties keep their numbering.</summary>
    public static List<int> LargestDegreeFirst(TracedGraph g)
    {
        int[] degree = new int[g.Size];
        foreach (var (u, v, _) in g.Edges)
        {
            degree[u]++;
            degree[v]++;
        }
        return Enumerable.Range(0, g.Size).OrderByDescending(u => degree[u]).ToList(); // OrderBy is stable
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGraph g = t.Graph("g", input.GetProperty("graph"));
        int[] order = input.GetProperty("order").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        GreedyColouring(g, t, order, "given order");

        t.Note("The same graph again, this time colouring the nodes with the most neighbours first");
        for (int u = 0; u < g.Size; u++)
        {
            g.SetValue(u, null);
            g.MarkNode(u, "idle");
        }
        GreedyColouring(g, t, LargestDegreeFirst(g), "degree order");
    }
}

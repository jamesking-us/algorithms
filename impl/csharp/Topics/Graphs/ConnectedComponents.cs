// Connected components: split an undirected graph into its separate pieces.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class ConnectedComponents
{
    /// <summary>Return the component number of each node. Components are numbered from 1 as they are found.</summary>
    public static int[] Label(TracedGraph g, Tracer t)
    {
        int[] component = new int[g.Size]; // 0 means not reached yet
        int count = 0;
        TracedQueue queue = t.Queue("queue", of: "g");

        for (int start = 0; start < g.Size; start++)
        {
            if (component[start] != 0)
            {
                continue; // already part of an earlier component
            }
            count++;
            t.Set("components", count);
            component[start] = count;
            g.SetValue(start, count);
            g.MarkNode(start, "frontier");
            queue.Push(start);

            while (!queue.IsEmpty)
            {
                int u = queue.Pop();
                g.MarkNode(u, "active");
                foreach (int v in g.Neighbors(u))
                {
                    if (component[v] == 0)
                    {
                        component[v] = count;
                        g.SetValue(v, count);
                        g.MarkEdge(u, v, "tree");
                        g.MarkNode(v, "frontier");
                        queue.Push(v);
                    }
                }
                g.MarkNode(u, "visited");
            }
        }
        return component;
    }

    public static void Run(JsonElement input, Tracer t) => Label(t.Graph("g", input.GetProperty("graph")), t);
}

// Hamiltonian path by backtracking: extend a path to an unvisited neighbour, and step back from every dead end.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class HamiltonianPath
{
    /// <summary>The path built so far, kept on a stack, and which nodes it already visits.</summary>
    private sealed class Search(TracedGraph g, Tracer t, bool cycle)
    {
        private readonly TracedStack _stack = t.Stack("path", of: "g");
        private readonly bool[] _onPath = new bool[g.Size];

        public readonly List<int> Path = [];

        /// <summary>Add u to the path and try to finish it from there. If that fails, take u off again and return false.</summary>
        public bool Extend(int u)
        {
            if (Path.Count > 0)
            {
                g.MarkEdge(Path[^1], u, "path");
            }
            Path.Add(u);
            _onPath[u] = true;
            _stack.Push(u);
            g.MarkNode(u, Path.Count == 1 ? "pivot" : "path");

            if (Path.Count == g.Size)
            {
                if (!cycle) // whether the path must also close up into a cycle
                {
                    return true;
                }
                foreach (int v in g.Neighbors(u))
                {
                    if (v == Path[0])
                    {
                        g.MarkEdge(u, v, "path"); // the edge back to the start closes the cycle
                        return true;
                    }
                }
            }
            else
            {
                foreach (int v in g.Neighbors(u))
                {
                    if (!_onPath[v] && Extend(v))
                    {
                        return true;
                    }
                }
            }

            // A dead end: no way on from u reaches every node. Step back.
            _stack.Pop();
            _onPath[u] = false;
            Path.RemoveAt(Path.Count - 1);
            g.MarkNode(u, "idle");
            if (Path.Count > 0)
            {
                g.MarkEdge(Path[^1], u, "idle");
            }
            return false;
        }
    }

    /// <summary>Return the nodes of a path that visits every node once (closing into a cycle if `cycle`), or an empty list if there is none.</summary>
    public static List<int> Find(TracedGraph g, Tracer t, bool cycle)
    {
        var search = new Search(g, t, cycle);
        // A cycle passes through every node, so it may as well start at the first; a path may start anywhere.
        int starts = cycle ? 1 : g.Size;
        for (int start = 0; start < starts; start++)
        {
            if (search.Extend(start))
            {
                foreach (int u in search.Path)
                {
                    g.MarkNode(u, "done");
                }
                t.Set("length", search.Path.Count);
                return search.Path;
            }
        }
        t.Note($"Every start has been tried: there is no Hamiltonian {(cycle ? "cycle" : "path")}");
        return [];
    }

    public static void Run(JsonElement input, Tracer t) =>
        Find(t.Graph("g", input.GetProperty("graph")), t, input.GetProperty("cycle").GetBoolean());
}

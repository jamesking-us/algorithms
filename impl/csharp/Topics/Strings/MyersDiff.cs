// Myers diff: the shortest edit script that turns sequence a into sequence b. In the edit graph a
// step right deletes a character of a, a step down inserts a character of b, and a diagonal step
// keeps a character the two share and costs nothing. For D = 0, 1, 2, ... the algorithm finds, on
// every diagonal, the furthest point reachable with D edits, until one of them is the far corner;
// then it walks back through the saved rounds to list the edits.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

public static class MyersDiff
{
    /// <summary>One label per row or column: an empty one for the start, then each character.</summary>
    private static List<string> Labels(string s)
    {
        var labels = new List<string> { "" };
        foreach (char ch in s)
        {
            labels.Add(ch.ToString());
        }
        return labels;
    }

    /// <summary>Explore until the corner is reached. Return, for every D tried, the furthest x on each
    /// diagonal after that round: entry k + offset is diagonal k, where k = x - y.</summary>
    private static List<int[]> ShortestEdit(string a, string b, TracedGrid graph, TracedGrid furthest, Tracer t)
    {
        int n = a.Length;
        int m = b.Length;
        int offset = n + m + 1;
        int[] v = new int[2 * offset + 1]; // v[k + offset]: the furthest x reached on diagonal k
        var history = new List<int[]>();
        for (int d = 0; d <= n + m; d++)
        {
            t.Set("edits", d);
            for (int k = -d; k <= d; k += 2)
            {
                // Reach diagonal k from a neighbour with one edit: down from k + 1 or right from k - 1,
                // whichever gets further.
                int x;
                if (k == -d || (k != d && v[k - 1 + offset] < v[k + 1 + offset]))
                {
                    x = v[k + 1 + offset]; // down: insert b[y - 1]
                }
                else
                {
                    x = v[k - 1 + offset] + 1; // right: delete a[x - 1]
                }
                int y = x - k;
                bool inside = x <= n && y <= m; // the loop also visits points past the edges, which are not drawn
                if (inside)
                {
                    graph.Set(y, x, d);
                }
                while (x < n && y < m && a[x] == b[y])
                {
                    x++; // a snake: matching characters cost nothing
                    y++;
                    graph.Set(y, x, d);
                    graph.Mark(y, x, "visited");
                }
                v[k + offset] = x;
                if (-m <= k && k <= n)
                {
                    furthest.Set(0, k + m, x);
                }
                if (x >= n && y >= m)
                {
                    history.Add((int[])v.Clone());
                    return history;
                }
            }
            history.Add((int[])v.Clone());
        }
        return history;
    }

    /// <summary>Follow the saved rounds from the corner back to the start. Return the edit script in order:
    /// ("keep", c), ("delete", c) or ("insert", c) for each character.</summary>
    private static List<(string Action, char C)> WalkBack(string a, string b, List<int[]> history, TracedGrid graph)
    {
        int n = a.Length;
        int m = b.Length;
        int offset = n + m + 1;
        var script = new List<(string Action, char C)>();
        int x = n;
        int y = m;
        for (int d = history.Count - 1; d > 0; d--)
        {
            int[] v = history[d - 1];
            int k = x - y;
            int previousK;
            if (k == -d || (k != d && v[k - 1 + offset] < v[k + 1 + offset]))
            {
                previousK = k + 1;
            }
            else
            {
                previousK = k - 1;
            }
            int previousX = v[previousK + offset];
            int previousY = previousX - previousK;
            while (x > previousX && y > previousY)
            {
                graph.Mark(y, x, "path");
                x--;
                y--;
                script.Add(("keep", a[x]));
            }
            graph.Mark(y, x, "path");
            if (x == previousX)
            {
                script.Add(("insert", b[previousY]));
            }
            else
            {
                script.Add(("delete", a[previousX]));
            }
            x = previousX;
            y = previousY;
        }
        while (x > 0) // the snake of round 0 runs back to the start
        {
            graph.Mark(y, x, "path");
            x--;
            y--;
            script.Add(("keep", a[x]));
        }
        graph.Mark(0, 0, "path");
        script.Reverse();
        return script;
    }

    /// <summary>The shortest edit script from a to b.</summary>
    public static List<(string Action, char C)> Diff(string a, string b, Tracer t)
    {
        TracedGrid graph = t.Table("edit graph", Labels(b), Labels(a));
        List<string> diagonals = Enumerable.Range(-b.Length, a.Length + b.Length + 1).Select(k => k.ToString()).ToList();
        TracedGrid furthest = t.Table("furthest x", ["x"], diagonals);
        TracedText output = t.Text("diff", "");
        List<int[]> history = ShortestEdit(a, b, graph, furthest, t);
        List<(string Action, char C)> script = WalkBack(a, b, history, graph);
        foreach (var (action, c) in script)
        {
            int at = output.Length;
            if (action == "keep")
            {
                output.Append(" " + c);
            }
            else if (action == "delete")
            {
                output.Append("-" + c);
                output.Mark(at, "rejected");
                output.Mark(at + 1, "rejected");
            }
            else
            {
                output.Append("+" + c);
                output.Mark(at, "done");
                output.Mark(at + 1, "done");
            }
        }
        return script;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("visited", "Snake");
        t.Legend("path", "Shortest edit path");
        t.Legend("rejected", "Deleted");
        t.Legend("done", "Inserted");
        Diff(input.GetProperty("a").GetString()!, input.GetProperty("b").GetString()!, t);
    }
}

// Test impact selection: after a change, run only the tests that the change can affect. The build
// knows which file imports which. From the changed file, follow those edges to everything that imports it,
// directly or through other files; the tests reached that way are selected and the rest are skipped. The
// answer is only as good as the graph: an import made while the program runs is on no list, and a test
// that depends on it is skipped although the change can break it.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class TestImpactSelection
{
    /// <summary>For each file, the files that import it. An edge (u, v) says that v imports u.</summary>
    public static List<List<int>> UsersOf(int files, IEnumerable<(int U, int V)> edges)
    {
        List<List<int>> users = Enumerable.Range(0, files).Select(_ => new List<int>()).ToList();
        foreach ((int u, int v) in edges)
        {
            users[u].Add(v);
        }
        return users;
    }

    /// <summary>Every file a change to `changed` can affect: the file itself and whatever imports it,
    /// through any number of files.</summary>
    public static bool[] ReachedFrom(int changed, IReadOnlyList<List<int>> users)
    {
        var reached = new bool[users.Count];
        reached[changed] = true;
        var waiting = new Stack<int>([changed]);
        while (waiting.Count > 0)
        {
            int u = waiting.Pop();
            foreach (int v in users[u])
            {
                if (!reached[v])
                {
                    reached[v] = true;
                    waiting.Push(v);
                }
            }
        }
        return reached;
    }

    /// <summary>The same walk over the edges the build has recorded, breadth first and shown: return
    /// which files the change can affect as far as the build knows.</summary>
    public static bool[] Select(TracedGraph g, IReadOnlyList<List<int>> users, int changed, bool[] isTest,
        TracedQueue worklist)
    {
        var reached = new bool[g.Size];
        reached[changed] = true;
        g.MarkNode(changed, "pivot");
        worklist.Push(changed);
        while (!worklist.IsEmpty)
        {
            int u = worklist.Pop();
            foreach (int v in users[u])
            {
                g.Inspect(u, v);
                if (reached[v])
                {
                    continue;
                }
                reached[v] = true;
                g.MarkEdge(u, v, "visited");
                g.MarkNode(v, isTest[v] ? "path" : "visited");
                worklist.Push(v);
            }
        }
        return reached;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("pivot", "Changed");
        t.Legend("visited", "Can be affected");
        t.Legend("path", "Test selected");
        t.Legend("done", "Test skipped");
        t.Legend("rejected", "Imported at run time: not in the build's graph");
        t.Legend("target", "Skipped, but the change reaches it");
        TracedGraph g = t.Graph("files", input.GetProperty("graph"));
        int files = g.Size;
        int changed = input.GetProperty("changed").GetInt32();
        List<int> tests = input.GetProperty("tests").EnumerateArray().Select(test => test.GetInt32()).ToList();
        List<int> seconds = input.GetProperty("seconds").EnumerateArray().Select(s => s.GetInt32()).ToList();
        var isTest = new bool[files];
        for (int k = 0; k < tests.Count; k++)
        {
            isTest[tests[k]] = true;
            g.SetValue(tests[k], seconds[k]);
        }
        List<(int U, int V)> unrecorded = input.GetProperty("unrecorded").EnumerateArray()
            .Select(edge => (edge[0].GetInt32(), edge[1].GetInt32())).ToList();
        foreach ((int u, int v) in unrecorded)
        {
            g.MarkEdge(u, v, "rejected");
            g.LabelEdge(u, v, "at run time");
        }
        List<(int U, int V)> everyEdge = g.Edges.Select(edge => (edge.U, edge.V)).ToList();
        List<(int U, int V)> recorded = everyEdge.Where(edge => !unrecorded.Contains(edge)).ToList();

        TracedQueue worklist = t.Queue("worklist", of: "files");
        bool[] reached = Select(g, UsersOf(files, recorded), changed, isTest, worklist);
        int selected = 0;
        int cost = 0;
        int total = 0;
        for (int k = 0; k < tests.Count; k++)
        {
            total += seconds[k];
            if (reached[tests[k]])
            {
                selected++;
                cost += seconds[k];
            }
            else
            {
                g.MarkNode(tests[k], "done");
            }
        }
        t.Set("tests selected", $"{selected} of {tests.Count}");
        t.Set("seconds to run", $"{cost} of {total}");

        bool[] really = ReachedFrom(changed, UsersOf(files, everyEdge)); // what the change can affect in fact
        List<int> missed = tests.Where(test => really[test] && !reached[test]).ToList();
        string name = g.Label(changed);
        if (missed.Count > 0)
        {
            foreach ((int u, int v) in unrecorded)
            {
                if (really[u])
                {
                    g.MarkEdge(u, v, "target");
                }
            }
            foreach (int test in missed)
            {
                g.MarkNode(test, "target");
            }
            string names = string.Join(", ", missed.Select(g.Label));
            t.Note($"The graph selects {selected} of {tests.Count} tests, {cost} of {total} seconds. But {name} also "
                + $"reaches {names}, through an import made at run time that the graph does not have. That was "
                + "skipped, and if the change breaks it nobody is told");
        }
        else if (selected == 0)
        {
            t.Note($"No test reaches {name}, so nothing is selected. That is a hole in the tests, not a sign that "
                + "the change is safe");
        }
        else if (selected == tests.Count)
        {
            t.Note($"Every test imports {name}, directly or through other files: all {tests.Count} are selected and "
                + "nothing is saved");
        }
        else
        {
            t.Note($"{selected} of {tests.Count} tests can be affected by the change to {name}. Running only those "
                + $"takes {cost} of {total} seconds");
        }
    }
}

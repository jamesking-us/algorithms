// Incremental build: after an edit, rebuild only what the edit can have changed. Each target's inputs
// are its own source and the outputs of the targets it depends on. Walk the targets in dependency order;
// if the hash of a target's inputs is the one recorded at the last build, its old output is still right (a
// cache hit), otherwise it is rebuilt. A rebuilt target whose output comes out the same as before changes
// nothing for the targets after it: the early cut-off. The compiler is a stand-in that hashes the source
// without its comments.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class IncrementalBuild
{
    private const int KeyWas = 0; // the columns of the table of hashes
    private const int KeyIs = 1;
    private const int OutputWas = 2;
    private const int OutputIs = 3;

    /// <summary>32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32
    /// bits.</summary>
    public static uint Fnv1a(string text)
    {
        uint h = 2166136261;
        foreach (char ch in text)
        {
            h ^= ch;
            h = unchecked(h * 16777619); // unsigned arithmetic keeps the low 32 bits
        }
        return h;
    }

    /// <summary>Fold a 32-bit hash to 16 bits by xoring its two halves, so that four hex digits show
    /// it.</summary>
    public static int Fold16(uint h) => (int)((h >> 16) ^ (h % 65536));

    /// <summary>A 16-bit hash as four hexadecimal digits.</summary>
    public static string Hex4(int h)
    {
        const string digits = "0123456789abcdef";
        string result = "";
        for (int shift = 12; shift >= 0; shift -= 4)
        {
            result += digits[(h >> shift) % 16];
        }
        return result;
    }

    /// <summary>The source as the compiler sees it: without a comment that starts at "#" or the spaces
    /// before it.</summary>
    public static string WithoutComment(string source)
    {
        int end = source.IndexOf('#');
        if (end < 0)
        {
            end = source.Length;
        }
        while (end > 0 && source[end - 1] == ' ')
        {
            end--;
        }
        return source[..end];
    }

    /// <summary>The hash of everything a target is built from: its source, byte for byte, and its inputs'
    /// outputs.</summary>
    public static int InputHash(string source, IReadOnlyList<int> inputs)
    {
        string text = source;
        foreach (int output in inputs)
        {
            text += "|" + Hex4(output);
        }
        return Fold16(Fnv1a(text));
    }

    /// <summary>Stand-in for the compiler. The output, here just its hash, depends on the source without
    /// its comments and on the outputs of the inputs.</summary>
    public static int CompileTarget(string source, IReadOnlyList<int> inputs)
    {
        string text = "out:" + WithoutComment(source);
        foreach (int output in inputs)
        {
            text += "|" + Hex4(output);
        }
        return Fold16(Fnv1a(text));
    }

    /// <summary>A topological order of the targets: every target comes after the targets it depends
    /// on.</summary>
    public static List<int> BuildOrder(int targets, IReadOnlyList<List<int>> needs)
    {
        int[] waiting = needs.Select(inputs => inputs.Count).ToArray(); // how many of its inputs are not yet in the order
        List<int> order = Enumerable.Range(0, targets).Where(v => waiting[v] == 0).ToList();
        int done = 0;
        while (done < order.Count)
        {
            int u = order[done];
            done++;
            for (int v = 0; v < targets; v++)
            {
                if (needs[v].Contains(u))
                {
                    waiting[v]--;
                    if (waiting[v] == 0)
                    {
                        order.Add(v);
                    }
                }
            }
        }
        return order;
    }

    /// <summary>Build every target. Return the input hash and the output hash recorded for each.</summary>
    public static (int[] Keys, int[] Outputs) FullBuild(IReadOnlyList<int> order, IReadOnlyList<List<int>> needs,
        IReadOnlyList<string> sources)
    {
        int[] keys = new int[sources.Count];
        int[] outputs = new int[sources.Count];
        foreach (int v in order)
        {
            List<int> inputs = needs[v].Select(u => outputs[u]).ToList();
            keys[v] = InputHash(sources[v], inputs);
            outputs[v] = CompileTarget(sources[v], inputs);
        }
        return (keys, outputs);
    }

    /// <summary>Bring every target up to date after an edit to the source of target `edited`. Return
    /// which targets were rebuilt and the output hash of each. With `byTimestamp` the rule is the older
    /// one: rebuild a target if its source or any of its inputs is newer than its output.</summary>
    public static (bool[] Rebuilt, int[] Outputs) Build(TracedGraph g, TracedGrid table, IReadOnlyList<int> order,
        IReadOnlyList<List<int>> needs, IReadOnlyList<string> sources, int[] oldKeys, int[] oldOutputs, int edited,
        bool byTimestamp)
    {
        bool[] rebuilt = new bool[sources.Count];
        int[] outputs = (int[])oldOutputs.Clone();
        foreach (int v in order)
        {
            g.MarkNode(v, "active");
            var inputs = new List<int>();
            bool newer = v == edited; // is something this target is built from newer than its output?
            foreach (int u in needs[v])
            {
                g.Inspect(u, v);
                inputs.Add(outputs[u]);
                if (rebuilt[u])
                {
                    newer = true;
                }
            }
            int key = InputHash(sources[v], inputs);
            table.SetText(v, KeyIs, Hex4(key));
            bool stale = byTimestamp ? newer : key != oldKeys[v];
            if (!stale)
            {
                table.SetText(v, OutputIs, Hex4(outputs[v]));
                g.MarkNode(v, "done"); // a cache hit: the output of the last build is reused
                continue;
            }
            rebuilt[v] = true;
            outputs[v] = CompileTarget(sources[v], inputs);
            table.SetText(v, OutputIs, Hex4(outputs[v]));
            if (outputs[v] == oldOutputs[v])
            {
                table.Mark(v, OutputIs, "pivot");
                g.MarkNode(v, "pivot"); // rebuilt, but nothing after it can tell
            }
            else
            {
                table.Mark(v, OutputIs, "frontier");
                g.MarkNode(v, "frontier");
            }
        }
        return (rebuilt, outputs);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Being checked");
        t.Legend("done", "Cache hit: not rebuilt");
        t.Legend("frontier", "Rebuilt");
        t.Legend("pivot", "Rebuilt, output unchanged");
        t.Legend("target", "Edited");
        TracedGraph g = t.Graph("targets", input.GetProperty("graph"));
        int n = g.Size;
        List<string> names = Enumerable.Range(0, n).Select(g.Label).ToList();
        List<List<int>> needs = Enumerable.Range(0, n).Select(_ => new List<int>()).ToList(); // the targets each target depends on
        foreach ((int u, int v, _) in g.Edges)
        {
            needs[v].Add(u);
        }
        List<string> sources = input.GetProperty("sources").EnumerateArray().Select(s => s.GetString()!).ToList();
        List<int> costs = input.GetProperty("costs").EnumerateArray().Select(c => c.GetInt32()).ToList();
        List<int> order = BuildOrder(n, needs);
        (int[] oldKeys, int[] oldOutputs) = FullBuild(order, needs, sources);
        TracedGrid table = t.Table("hashes", names, ["inputs were", "inputs are", "output was", "output is"]);
        for (int v = 0; v < n; v++)
        {
            table.SetText(v, KeyWas, Hex4(oldKeys[v]));
            table.SetText(v, OutputWas, Hex4(oldOutputs[v]));
        }
        JsonElement edit = input.GetProperty("edit");
        int edited = edit.GetProperty("target").GetInt32();
        sources[edited] = edit.GetProperty("source").GetString()!;
        table.Mark(edited, KeyWas, "target");
        t.Note($"The source of {names[edited]} is edited to: {sources[edited]}");
        bool byTimestamp = input.GetProperty("rule").GetString() == "timestamp";
        (bool[] rebuilt, int[] outputs) = Build(g, table, order, needs, sources, oldKeys, oldOutputs, edited, byTimestamp);
        int work = Enumerable.Range(0, n).Where(v => rebuilt[v]).Sum(v => costs[v]);
        int count = rebuilt.Count(r => r);
        int total = costs.Sum();
        bool unchanged = outputs.SequenceEqual(oldOutputs);
        t.Set("targets rebuilt", $"{count} of {n}");
        t.Set("seconds of work", $"{work} of {total}");
        if (byTimestamp && unchanged)
        {
            t.Note($"By timestamps {count} of {n} targets were rebuilt, and every output came out as it was");
        }
        else if (count == n)
        {
            t.Note($"Every target is built from {names[edited]}, directly or through others, so all {n} are rebuilt: "
                + "nothing is saved");
        }
        else if (count == 1 && unchanged)
        {
            t.Note($"{names[edited]} was rebuilt and its output did not change, so the build stops there: "
                + $"1 of {n} targets, {work} of {total} seconds");
        }
        else
        {
            t.Note($"{count} of {n} targets were rebuilt, {work} of {total} seconds; the rest were cache hits");
        }
    }
}

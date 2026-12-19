using System.Runtime.CompilerServices;
using System.Text.Json;
using Algoviz;
using Xunit;

namespace Algoviz.Tests;

/// <summary>Tests for the tracer library itself: the PRNG against the shared vectors, and events.</summary>
public class TracerTests
{
    private static string SpecDir([CallerFilePath] string here = "") =>
        Path.Combine(Path.GetDirectoryName(here)!, "..", "..", "..", "spec");

    [Fact]
    public void PrngMatchesSharedVectors()
    {
        using var spec = JsonDocument.Parse(File.ReadAllText(Path.Combine(SpecDir(), "prng-vectors.json")));
        foreach (var vector in spec.RootElement.GetProperty("vectors").EnumerateArray())
        {
            ulong seed = ulong.Parse(vector.GetProperty("seed").GetString()!);
            var a = new Prng(seed);
            foreach (var expected in vector.GetProperty("next_u64").EnumerateArray())
                Assert.Equal(ulong.Parse(expected.GetString()!), a.NextU64());
            var b = new Prng(seed);
            foreach (var expected in vector.GetProperty("next_int_100").EnumerateArray())
                Assert.Equal(expected.GetInt32(), b.NextInt(100));
            var c = new Prng(seed);
            foreach (var expected in vector.GetProperty("next_double").EnumerateArray())
                Assert.Equal(expected.GetDouble(), c.NextDouble());
            var d = new Prng(seed);
            var items = Enumerable.Range(0, 10).ToList();
            d.Shuffle(items);
            Assert.Equal(vector.GetProperty("shuffle_0_to_9").EnumerateArray().Select(v => v.GetInt32()), items);
            var g = new Prng(seed);
            foreach (var expected in vector.GetProperty("next_gaussian").EnumerateArray())
                Assert.Equal(expected.GetDouble(), g.NextGaussian());
        }
    }

    [Fact]
    public void FmathMatchesSharedVectors()
    {
        using var spec = JsonDocument.Parse(File.ReadAllText(Path.Combine(SpecDir(), "fmath-vectors.json")));
        var functions = new Dictionary<string, Func<double, double>>
        {
            ["exp"] = Fmath.Exp, ["log"] = Fmath.Log, ["sin"] = Fmath.Sin,
            ["cos"] = Fmath.Cos, ["tanh"] = Fmath.Tanh, ["sigmoid"] = Fmath.Sigmoid,
        };
        foreach (var (name, f) in functions)
        {
            var cases = spec.RootElement.GetProperty("functions").GetProperty(name);
            Assert.True(cases.GetArrayLength() > 0);
            foreach (var entry in cases.EnumerateArray())
                Assert.Equal(BitConverter.DoubleToInt64Bits(entry[1].GetDouble()), BitConverter.DoubleToInt64Bits(f(entry[0].GetDouble())));
        }
    }

    [Fact]
    public void EventsCarryLineNumbers()
    {
        var output = new StringWriter();
        var t = new Tracer(output);
        var a = t.Array("a", [3, 1, 2]);
        Assert.True(a.Less(1, 0));
        a.Swap(0, 1);
        Assert.Equal([1, 3, 2], a.ToArray());
        string[] lines = output.ToString().Split('\n', StringSplitOptions.RemoveEmptyEntries);
        Assert.Equal(3, lines.Length);
        foreach (string line in lines)
            Assert.True(JsonDocument.Parse(line).RootElement.GetProperty("line").GetInt32() > 0);
    }

    [Fact]
    public void DisabledTracerStillWorks()
    {
        var a = Tracer.None().Array("a", [2, 1]);
        a.Swap(0, 1);
        Assert.Equal([1, 2], a.ToArray());
    }

    /// <summary>The calls behind spec/tracer-vectors.json, as in impl/python/tests/test_tracer_extensions.py.</summary>
    private static void RecordExtensions(Tracer t)
    {
        var g = t.EmptyGraph("history", true, "layers");
        int a = g.AddNode("A");
        int b = g.AddNode("B", 0.5, 0.25);
        g.AddEdge(a, b);
        int c = g.AddNode("C");
        g.AddEdge(b, c, 2.5);
        g.AddEdge(a, c);
        g.RemoveEdge(a, b);
        Assert.Equal(3, g.Size);
        Assert.Equal([(1, 2, 2.5), (0, 2, 1.0)], g.Edges);
        Assert.Equal([2], g.Neighbors(a).ToList());

        using var spec = JsonDocument.Parse("""{"directed":false,"nodes":[{"label":"X"},{"label":"Y"}],"edges":[[0,1]]}""");
        var h = t.Graph("h", spec.RootElement, "layers-down");
        h.RemoveEdge(1, 0);
        Assert.Empty(h.Edges);

        var chart = t.Plot("chart", ["cost", "queue"], "step", "size", logY: true, yMin: 1, yMax: 1000, steps: ["queue"]);
        chart.Add("queue", 1, 4);
        chart.Reference("budget", 250.5);
        chart.Reference("budget", null);

        using var bounds = JsonDocument.Parse("""{"x_min":0,"x_max":1,"y_min":0,"y_max":1}""");
        var plane = t.Plane("region", bounds.RootElement);
        plane.SetField(2, 2, (x, y) => x + y, lo: 0, hi: 4);
        plane.Path("box", [(0.25, 0.25), (0.75, 0.25), (0.75, 0.75)], state: "tree", fill: true);

        var q = t.SymbolQueue("ready");
        q.Push("P1");
        q.Push("P2");
        Assert.Equal("P1", q.Pop());
        var words = t.SymbolList("words");
        words.Append("cat");
        var jobs = t.SymbolPriorityQueue("jobs");
        jobs.Push("b", 2);
        jobs.Push("a", 2);
        jobs.Push("c", 1);
        Assert.Equal("c", jobs.Pop());
        Assert.Equal("a", jobs.Pop());

        var counts = t.LabelledArray("counts", [3, 0, 2], ["a", "b", "c"]);
        counts.Swap(0, 2);
    }

    /// <summary>Key order kept, numbers compared as numbers.</summary>
    private static string Canonical(JsonElement value) => value.ValueKind switch
    {
        JsonValueKind.Number => value.GetDouble().ToString("R", System.Globalization.CultureInfo.InvariantCulture),
        JsonValueKind.Array => "[" + string.Join(",", value.EnumerateArray().Select(Canonical)) + "]",
        JsonValueKind.Object => "{" + string.Join(",", value.EnumerateObject().Where(p => p.Name != "line")
            .Select(p => JsonSerializer.Serialize(p.Name) + ":" + Canonical(p.Value))) + "}",
        _ => value.GetRawText(),
    };

    [Fact]
    public void ExtensionsMatchSharedVectors()
    {
        var output = new StringWriter();
        RecordExtensions(new Tracer(output));
        string[] lines = output.ToString().Split('\n', StringSplitOptions.RemoveEmptyEntries);
        using var vectors = JsonDocument.Parse(File.ReadAllText(Path.Combine(SpecDir(), "tracer-vectors.json")));
        var expected = vectors.RootElement.GetProperty("events").EnumerateArray().Select(Canonical).ToList();
        var actual = lines.Select(line =>
        {
            using var doc = JsonDocument.Parse(line);
            Assert.True(doc.RootElement.GetProperty("line").GetInt32() > 0);
            return Canonical(doc.RootElement);
        }).ToList();
        Assert.Equal(expected, actual);
    }

    [Fact]
    public void RunnerFindsTopicsByName() => Assert.NotNull(Runner.FindTopic("sorting/quicksort"));
}

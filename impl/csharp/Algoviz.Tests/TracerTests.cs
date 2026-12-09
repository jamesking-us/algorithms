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

    [Fact]
    public void RunnerFindsTopicsByName() => Assert.NotNull(Runner.FindTopic("sorting/quicksort"));
}

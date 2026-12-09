using System.Reflection;
using System.Text;
using System.Text.Json;

namespace Algoviz;

/// <summary>
/// Runs topics and writes their traces.
/// Usage: Algoviz &lt;manifest&gt;
/// Each manifest line is: topic-id TAB input-name TAB input-path TAB output-path
/// </summary>
public static class Runner
{
    public static int Main(string[] args)
    {
        if (args.Length != 1)
        {
            Console.Error.WriteLine("usage: Algoviz <manifest>");
            return 2;
        }
        foreach (string line in File.ReadLines(args[0]))
        {
            if (line.Length == 0) continue;
            string[] parts = line.Split('\t');
            var run = FindTopic(parts[0]);
            if (run is null)
            {
                Console.Error.WriteLine($"unknown topic: {parts[0]}");
                return 1;
            }
            using var input = JsonDocument.Parse(File.ReadAllText(parts[2]));
            using var output = new StreamWriter(parts[3], false, new UTF8Encoding(false));
            var tracer = new Tracer(output);
            tracer.Header(parts[0], parts[1]);
            run.Invoke(null, [input.RootElement, tracer]);
        }
        return 0;
    }

    /// <summary>`sorting/quick-sort` is implemented by `Topics.Sorting.QuickSort.Run`.</summary>
    public static MethodInfo? FindTopic(string id)
    {
        var segments = id.Split('/').Select(segment =>
            string.Concat(segment.Split('-').Select(word => char.ToUpperInvariant(word[0]) + word[1..])));
        Type? type = typeof(Runner).Assembly.GetType("Topics." + string.Join('.', segments));
        return type?.GetMethod("Run", [typeof(JsonElement), typeof(Tracer)]);
    }
}

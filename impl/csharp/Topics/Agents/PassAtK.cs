// pass@k and pass^k: run every task of an eval several times and ask two questions of the first k
// attempts. pass@k is the share of tasks where at least one of them passed; pass^k is the share where
// all of them passed. As k grows the first can only climb and the second can only fall.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class PassAtK
{
    /// <summary>A stand-in for running an agent: attempt j at task i passes with probability rates[i]
    /// percent. Fill the grid, one row per task, and return the outcomes.</summary>
    public static bool[][] NoisyAttempts(IReadOnlyList<int> rates, int attempts, Prng prng, TracedGrid grid)
    {
        var outcomes = new bool[rates.Count][];
        for (int task = 0; task < rates.Count; task++)
        {
            outcomes[task] = new bool[attempts];
            for (int attempt = 0; attempt < attempts; attempt++)
            {
                bool passed = prng.NextInt(100) < rates[task];
                grid.Set(task, attempt, passed ? 1 : 0);
                grid.Mark(task, attempt, passed ? "done" : "rejected");
                outcomes[task][attempt] = passed;
            }
        }
        return outcomes;
    }

    /// <summary>For k = 1 .. the number of attempts, count the tasks with at least one pass among their
    /// first k attempts, and the tasks whose first k attempts all passed. Return the two lists of
    /// counts.</summary>
    public static (List<int> AtLeastOne, List<int> EveryTime) PassCurves(TracedGrid grid, Tracer t)
    {
        int tasks = grid.Rows;
        int attempts = grid.Cols;
        TracedGrid byK = t.Table("tasks counted", ["pass@k", "pass^k"],
            Enumerable.Range(1, attempts).Select(k => $"k={k}").ToList());
        TracedPlot chart = t.Plot("share of tasks", ["pass@k", "pass^k"], "k", "share of tasks");
        var anyPassed = new bool[tasks]; // so far, over attempts 1..k
        var allPassed = Enumerable.Repeat(true, tasks).ToArray();
        var atLeastOne = new List<int>();
        var everyTime = new List<int>();
        for (int k = 1; k <= attempts; k++)
        {
            t.Set("k", k);
            for (int task = 0; task < tasks; task++)
            {
                bool passed = grid.Get(task, k - 1) == 1;
                anyPassed[task] = anyPassed[task] || passed;
                allPassed[task] = allPassed[task] && passed;
            }
            int some = anyPassed.Count(p => p);
            int every = allPassed.Count(p => p);
            byK.Set(0, k - 1, some);
            byK.Set(1, k - 1, every);
            chart.Add("pass@k", k, (double)some / tasks);
            chart.Add("pass^k", k, (double)every / tasks);
            atLeastOne.Add(some);
            everyTime.Add(every);
        }
        return (atLeastOne, everyTime);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Pass");
        t.Legend("rejected", "Fail");
        var rates = input.GetProperty("rates").EnumerateArray().Select(r => r.GetInt32()).ToList();
        int attempts = input.GetProperty("attempts").GetInt32();
        int tasks = rates.Count;
        TracedGrid grid = t.Table("attempts",
            Enumerable.Range(1, tasks).Select(i => $"task {i}").ToList(),
            Enumerable.Range(1, attempts).Select(j => j.ToString()).ToList());
        NoisyAttempts(rates, attempts, new Prng(input.GetProperty("seed").GetUInt64()), grid);
        var (atLeastOne, everyTime) = PassCurves(grid, t);
        t.Note($"With one attempt {atLeastOne[0]} of {tasks} tasks pass. With {attempts} attempts, "
            + $"{atLeastOne[^1]} pass at least once (pass@{attempts}) and {everyTime[^1]} pass every time (pass^{attempts})");
    }
}

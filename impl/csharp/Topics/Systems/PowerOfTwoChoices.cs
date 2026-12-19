// The power of two choices: balls (requests) are placed in bins (servers) one at a time. Placing each
// ball in a random bin leaves some bins far fuller than average. Looking at two random bins and taking
// the less loaded one brings the fullest bin down to near the average, almost as well as always taking
// the least loaded bin of all, which needs to know every load. When the loads a dispatcher sees are
// stale, refreshed only every few balls, "least loaded" sends a whole batch to the same bin, while two
// random choices spread it.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class PowerOfTwoChoices
{
    private static readonly string[] Strategies = ["random", "two choices", "least loaded"];

    /// <summary>The bin with the smallest load; the first such bin on a tie.</summary>
    private static int Least(int[] loads)
    {
        int best = 0;
        for (int b = 1; b < loads.Length; b++)
        {
            if (loads[b] < loads[best])
            {
                best = b;
            }
        }
        return best;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int bins = input.GetProperty("bins").GetInt32();
        int balls = input.GetProperty("balls").GetInt32();
        int stale = input.GetProperty("stale").GetInt32(); // loads are refreshed every `stale` balls; 1 is fresh
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        t.Legend("target", "Fullest bin");
        List<string> labels = Enumerable.Range(0, bins).Select(b => b.ToString()).ToList();
        TracedArray[] arrays = Strategies.Select(name => t.LabelledArray(name, new int[bins], labels)).ToArray();
        TracedPlot chart = t.Plot("fullest bin", Strategies, "balls placed", "balls in the fullest bin", steps: Strategies);
        chart.Reference("average at the end", (double)balls / bins);
        int[][] loads = Strategies.Select(_ => new int[bins]).ToArray();
        int[][] seen = Strategies.Select(_ => new int[bins]).ToArray(); // the loads as the dispatcher last saw them
        int[] fullest = [0, 0, 0];
        int[] top = [-1, -1, -1]; // a bin holding that many, marked
        foreach (string name in Strategies)
        {
            chart.Add(name, 0, 0);
        }
        for (int ball = 0; ball < balls; ball++)
        {
            if (ball % stale == 0)
            {
                if (ball == stale && stale > 1)
                {
                    t.Note($"The loads are refreshed. Until now least loaded sent every ball to bin {Least(seen[2])}: " +
                           $"on loads up to {stale} balls old it looked the emptiest every time");
                }
                for (int s = 0; s < Strategies.Length; s++)
                {
                    seen[s] = (int[])loads[s].Clone();
                }
            }
            int first = prng.NextInt(bins);
            int second = prng.NextInt(bins - 1);
            if (second >= first)
            {
                second++; // two different bins
            }
            arrays[1].Pointer("first", first);
            arrays[1].Pointer("second", second);
            int other = prng.NextInt(bins);
            int[] chosen = [other, seen[1][first] <= seen[1][second] ? first : second, Least(seen[2])];
            for (int s = 0; s < Strategies.Length; s++)
            {
                int b = chosen[s];
                loads[s][b]++;
                arrays[s].Set(b, loads[s][b]);
                if (loads[s][b] > fullest[s])
                {
                    fullest[s] = loads[s][b];
                    chart.Add(Strategies[s], ball + 1, fullest[s]);
                    if (top[s] != b)
                    {
                        if (top[s] >= 0)
                        {
                            arrays[s].Mark(top[s], "idle");
                        }
                        arrays[s].Mark(b, "target");
                        top[s] = b;
                    }
                }
            }
        }
        arrays[1].Pointer("first", -1);
        arrays[1].Pointer("second", -1);
        for (int s = 0; s < Strategies.Length; s++)
        {
            chart.Add(Strategies[s], balls, fullest[s]);
        }
        t.Note($"{balls} balls in {bins} bins. Fullest bin: random {fullest[0]}, two choices {fullest[1]}, " +
               $"least loaded {fullest[2]}");
    }
}

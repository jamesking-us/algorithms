// The Viterbi algorithm: the most likely sequence of hidden states behind a sequence of observations.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class Viterbi
{
    /// <summary>
    /// Return the cost of the cheapest sequence of states that explains the observations, and that sequence.
    /// Every number in the model is a cost: the negative logarithm of a probability, scaled and rounded to a
    /// whole number. Adding costs multiplies probabilities, so the cheapest sequence is the most likely one.
    /// start[s] is the cost of beginning in state s, transition[r][s] of moving from r to s, and emission[s][o]
    /// of seeing symbol o while in state s. There must be at least one observation.
    /// </summary>
    public static (int Cost, int[] Path) Decode(string[] states, string[] symbols, int[] start, int[][] transition,
        int[][] emission, int[] observations, Tracer t)
    {
        int n = states.Length, steps = observations.Length;
        t.Set("observations", string.Join(" ", observations.Select(o => symbols[o])));
        // Tiles are narrow: a number and an initial.
        List<string> rowLabels = Enumerable.Range(0, n).Select(s => $"{s} {states[s][0]}").ToList();
        List<string> colLabels = observations.Select(o => symbols[o][..1]).ToList();
        TracedGrid cost = t.Table("cost", rowLabels, colLabels); // cost[s][k]: the cheapest way to be in state s at step k
        TracedGrid source = t.Table("from", rowLabels, colLabels); // from[s][k]: the state before s on that cheapest way
        for (int s = 0; s < n; s++)
        {
            cost.Set(s, 0, start[s] + emission[s][observations[0]]);
        }

        for (int k = 1; k < steps; k++)
        {
            for (int s = 0; s < n; s++)
            {
                int best = -1, bestFrom = 0;
                for (int r = 0; r < n; r++) // the cheapest way to arrive in s: through which state r?
                {
                    int arrive = cost.Get(r, k - 1) + transition[r][s];
                    if (best == -1 || arrive < best) // on a tie the earlier state stays
                    {
                        (best, bestFrom) = (arrive, r);
                    }
                }
                cost.Set(s, k, best + emission[s][observations[k]]);
                source.Set(s, k, bestFrom);
            }
        }

        // The cheapest cell of the last column ends the best sequence.
        int last = 0;
        int total = cost.Get(0, steps - 1);
        for (int s = 1; s < n; s++)
        {
            int ending = cost.Get(s, steps - 1);
            if (ending < total)
            {
                (last, total) = (s, ending);
            }
        }
        t.Set("total cost", total);

        // Walk back along the from-table: each cell names the state before it.
        int[] path = new int[steps];
        int state = last;
        for (int k = steps - 1; k >= 0; k--)
        {
            path[k] = state;
            cost.Mark(state, k, "path");
            if (k > 0)
            {
                state = source.Get(state, k);
            }
        }
        t.Set("states", string.Join(" ", path.Select(s => states[s])));
        return (total, path);
    }

    private static string[] Strings(JsonElement list) => list.EnumerateArray().Select(v => v.GetString()!).ToArray();

    private static int[] Numbers(JsonElement list) => list.EnumerateArray().Select(v => v.GetInt32()).ToArray();

    private static int[][] Matrix(JsonElement rows) => rows.EnumerateArray().Select(Numbers).ToArray();

    public static void Run(JsonElement input, Tracer t) =>
        Decode(
            Strings(input.GetProperty("states")),
            Strings(input.GetProperty("symbols")),
            Numbers(input.GetProperty("start")),
            Matrix(input.GetProperty("transition")),
            Matrix(input.GetProperty("emission")),
            Numbers(input.GetProperty("observations")),
            t);
}

// Hopfield network: store a few binary pictures in the weights between every pair of units, then recall one from a damaged copy.
//
// Each unit is +1 or -1. Hebbian storage sets the weight between units i and j to the sum, over the stored
// patterns, of x_i * x_j: units that agree in the patterns excite each other, units that disagree inhibit
// each other. (Textbooks often divide by the number of units; that changes no sign, so no decision.)
// Recall updates one unit at a time, in a random order: the unit takes the sign of its input, the weighted
// sum of all the others. Each such update can only lower the energy E = -1/2 * sum of w_ij * s_i * s_j, so
// the state slides downhill until no unit wants to change.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class HopfieldNetwork
{
    private static string StateOf(int unit) => unit == 1 ? "frontier" : "visited"; // on, off

    /// <summary>Hebbian learning: w_ij is the sum over the patterns of x_i * x_j, and no unit connects to itself.</summary>
    public static int[,] Store(List<int[]> patterns)
    {
        int units = patterns[0].Length;
        var weights = new int[units, units];
        for (int i = 0; i < units; i++)
        {
            for (int j = 0; j < units; j++)
            {
                if (i != j)
                {
                    int total = 0;
                    foreach (int[] pattern in patterns)
                    {
                        total += pattern[i] * pattern[j];
                    }
                    weights[i, j] = total;
                }
            }
        }
        return weights;
    }

    /// <summary>The input to unit i: the weighted sum of every other unit's state.</summary>
    public static int Field(int[,] weights, int[] state, int i)
    {
        int total = 0;
        for (int j = 0; j < state.Length; j++)
        {
            total += weights[i, j] * state[j];
        }
        return total;
    }

    /// <summary>E = -1/2 * sum over i and j of w_ij * s_i * s_j. Stored patterns sit at the bottom of valleys.</summary>
    public static int Energy(int[,] weights, int[] state)
    {
        int total = 0;
        for (int i = 0; i < state.Length; i++)
        {
            total += state[i] * Field(weights, state, i);
        }
        return -total / 2; // the sum counts every pair twice, so it is even
    }

    /// <summary>Update units one at a time until a whole sweep changes nothing. Returns the number of sweeps made.</summary>
    public static int Recall(int[,] weights, int[] state, TracedGrid picture, TracedPlot chart, Tracer t, int maxSweeps, Prng prng)
    {
        int units = state.Length;
        int cols = picture.Cols;
        int updates = 0;
        for (int sweep = 1; sweep <= maxSweeps; sweep++)
        {
            t.Set("sweep", sweep);
            List<int> order = Enumerable.Range(0, units).ToList();
            prng.Shuffle(order); // asynchronous: a fresh random order every sweep
            int flips = 0;
            foreach (int i in order)
            {
                picture.Get(i / cols, i % cols);
                int h = Field(weights, state, i);
                int wanted = state[i];
                if (h > 0)
                {
                    wanted = 1;
                }
                else if (h < 0)
                {
                    wanted = -1; // an input of exactly 0 leaves the unit as it is
                }
                updates++;
                if (wanted != state[i])
                {
                    state[i] = wanted;
                    picture.Mark(i / cols, i % cols, StateOf(wanted));
                    flips++;
                    chart.Add("energy", updates, Energy(weights, state));
                }
            }
            t.Set("flips", flips);
            if (flips == 0)
            {
                t.Note("A whole sweep changed nothing: the state is a minimum of the energy");
                return sweep;
            }
        }
        return maxSweeps;
    }

    /// <summary>A picture of '#' (on, +1) and '.' (off, -1), read row by row.</summary>
    private static int[] ToUnits(JsonElement rows) =>
        rows.EnumerateArray().SelectMany(row => row.GetString()!).Select(ch => ch == '#' ? 1 : -1).ToArray();

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "On (+1)");
        t.Legend("visited", "Off (-1)");
        List<int[]> patterns = input.GetProperty("patterns").EnumerateArray().Select(ToUnits).ToList();
        JsonElement start = input.GetProperty("start");
        int rows = start.GetArrayLength();
        int cols = start[0].GetString()!.Length;
        JsonElement blank = JsonSerializer.SerializeToElement(new { cells = Enumerable.Repeat(new string('.', cols), rows) });
        for (int p = 0; p < patterns.Count; p++)
        {
            TracedGrid shown = t.Grid("pattern " + (p + 1), blank);
            for (int i = 0; i < rows * cols; i++)
            {
                if (patterns[p][i] == 1)
                {
                    shown.Mark(i / cols, i % cols, StateOf(1));
                }
            }
        }
        int[,] weights = Store(patterns);
        t.Note($"Stored {patterns.Count} patterns: each weight is the sum of x_i * x_j over them");

        int[] state = ToUnits(start);
        TracedGrid picture = t.Grid("state", blank);
        for (int i = 0; i < rows * cols; i++)
        {
            picture.Mark(i / cols, i % cols, StateOf(state[i]));
        }
        TracedPlot chart = t.Plot("energy", ["energy"], "update", "energy");
        chart.Add("energy", 0, Energy(weights, state));
        Recall(weights, state, picture, chart, t, input.GetProperty("max_sweeps").GetInt32(), new Prng(input.GetProperty("seed").GetUInt64()));

        // Which stored pattern, if any, came back? A pattern's negative is a minimum too.
        for (int p = 0; p < patterns.Count; p++)
        {
            int overlap = 0;
            for (int i = 0; i < state.Length; i++)
            {
                overlap += state[i] * patterns[p][i];
            }
            t.Set("overlap " + (p + 1), overlap);
            if (overlap == state.Length)
            {
                t.Note($"Recalled pattern {p + 1} exactly");
            }
            else if (overlap == -state.Length)
            {
                t.Note($"Recalled the negative of pattern {p + 1}: flipping every unit leaves the energy unchanged");
            }
        }
    }
}

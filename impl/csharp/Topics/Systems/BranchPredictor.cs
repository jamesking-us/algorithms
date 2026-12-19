// Branch predictors: guess whether each conditional branch will be taken before it is known, and count
// the wrong guesses. Four predictors see the same branches: always-taken; one bit per table entry (what
// the branch did last time); a two-bit saturating counter per entry (which takes two surprises to change
// its mind); and two-bit counters indexed by the last two outcomes of all branches (global history).
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public sealed class BranchPredictor
{
    private const int Slots = 4; // entries in a table: a branch at address pc uses entry pc mod 4; two history bits make 4 patterns
    private const int Always = 0, OneBit = 1, TwoBit = 2, History = 3; // rows of the predictors table
    private static readonly string[] Names = ["always taken", "one-bit", "two-bit", "history"];
    private const int MissColumn = Slots; // the column of wrong guesses

    private readonly TracedGrid _table;
    private int _history; // the last two outcomes as a number: older outcome in the high bit, taken = 1

    public int[] Misses { get; } = [0, 0, 0, 0];

    public BranchPredictor(TracedGrid table)
    {
        _table = table;
        for (int slot = 0; slot < Slots; slot++)
        {
            table.Set(OneBit, slot, 0); // "not taken last time"
            table.Set(TwoBit, slot, 1); // weakly not taken
            table.Set(History, slot, 1);
        }
        for (int row = 0; row < 4; row++)
        {
            table.Set(row, MissColumn, 0);
        }
    }

    /// <summary>The branches a small program executes, as (address, taken) pairs. Each round every branch runs
    /// once, in order. A branch with a pattern such as "TTTN" (a loop of four trips) repeats it for ever; a branch
    /// with a percentage is taken at random that often.</summary>
    public static List<(int Pc, bool Taken)> BranchTrace(JsonElement branches, int rounds, Prng prng)
    {
        List<(int Pc, bool Taken)> trace = [];
        for (int r = 0; r < rounds; r++)
        {
            foreach (JsonElement branch in branches.EnumerateArray())
            {
                bool taken;
                if (branch.TryGetProperty("pattern", out JsonElement text))
                {
                    string pattern = text.GetString()!;
                    taken = pattern[r % pattern.Length] == 'T';
                }
                else
                {
                    taken = prng.NextInt(100) < branch.GetProperty("percent").GetInt32();
                }
                trace.Add((branch.GetProperty("pc").GetInt32(), taken));
            }
        }
        return trace;
    }

    /// <summary>A two-bit saturating counter after one more outcome: up for taken, down for not, within 0 to 3.</summary>
    public static int Counted(int counter, bool taken)
    {
        if (taken)
        {
            return counter < 3 ? counter + 1 : 3;
        }
        return counter > 0 ? counter - 1 : 0;
    }

    /// <summary>Every predictor guesses the branch at pc, then learns the outcome. Returns the four guesses.</summary>
    public bool[] Branch(int pc, bool taken)
    {
        int slot = pc % Slots;
        int last = _table.Get(OneBit, slot);
        int counter = _table.Get(TwoBit, slot);
        int byHistory = _table.Get(History, _history);
        bool[] guesses = [true, last == 1, counter >= 2, byHistory >= 2];
        for (int row = 0; row < 4; row++)
        {
            if (guesses[row] != taken)
            {
                Misses[row]++;
                _table.Set(row, MissColumn, Misses[row]);
            }
        }
        if ((last == 1) != taken)
        {
            _table.Set(OneBit, slot, taken ? 1 : 0);
        }
        if (Counted(counter, taken) != counter)
        {
            _table.Set(TwoBit, slot, Counted(counter, taken));
        }
        if (Counted(byHistory, taken) != byHistory)
        {
            _table.Set(History, _history, Counted(byHistory, taken));
        }
        _history = (_history * 2 + (taken ? 1 : 0)) % Slots;
        return guesses;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        List<(int Pc, bool Taken)> trace = BranchTrace(input.GetProperty("branches"), input.GetProperty("rounds").GetInt32(),
            new Prng(input.GetProperty("seed").GetUInt64()));
        TracedText outcomes = t.Text("outcomes", string.Concat(trace.Select(step => step.Taken ? "T" : "N")));
        TracedGrid table = t.Table("predictors", Names, ["0 / NN", "1 / NT", "2 / TN", "3 / TT", "misses"]);
        TracedPlot chart = t.Plot("accuracy", Names, "branches seen", "percent right");
        var predictors = new BranchPredictor(table);
        int shown = -1;
        for (int i = 0; i < trace.Count; i++)
        {
            (int pc, bool taken) = trace[i];
            outcomes.Pointer("now", i);
            if (pc != shown)
            {
                shown = pc;
                t.Set("branch", $"address {pc}, entry {pc % Slots}");
            }
            predictors.Branch(pc, taken);
            for (int row = 0; row < 4; row++)
            {
                chart.Add(Names[row], i + 1, 100.0 * (i + 1 - predictors.Misses[row]) / (i + 1));
            }
        }
        outcomes.Pointer("now", -1);
        string wrong = string.Join(", ", Enumerable.Range(0, 4).Select(row => $"{Names[row]} {predictors.Misses[row]}"));
        t.Note($"Wrong guesses out of {trace.Count}: {wrong}");
    }
}

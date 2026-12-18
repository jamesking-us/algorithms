// Coverage-guided fuzzing: feed a program inputs made by small random changes to earlier inputs, and
// watch which branches each run reaches. An input that reaches a branch no earlier input reached is kept
// in the corpus and mutated further, so the fuzzer climbs through nested checks one at a time instead of
// having to guess them all at once. The target is a stand-in for a parser: a chain of checks on the bytes
// of its input, with a bug behind the last one.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class CoverageGuidedFuzzing
{
    private const int Shown = 5; // how many runs are shown in full before the trace skips to the ones that find something

    /// <summary>One check of the program under test: the bytes from `At` on must equal `Text`.</summary>
    public readonly record struct Check(int At, string Text);

    /// <summary>The program under test. Each check compares some bytes of the input with a constant and is
    /// only reached if the one before it passed. Return how many passed; all of them means the bug.</summary>
    public static int ChecksPassed(string data, IReadOnlyList<Check> checks)
    {
        int passed = 0;
        foreach (Check check in checks)
        {
            if (string.CompareOrdinal(data, check.At, check.Text, 0, check.Text.Length) != 0)
            {
                break;
            }
            passed++;
        }
        return passed;
    }

    /// <summary>Change the input in one place: one byte to a random value or, if there is a dictionary,
    /// half of the time a whole dictionary word written over the bytes at a random position.</summary>
    public static void Mutate(TracedText trial, string alphabet, IReadOnlyList<string> dictionary, Prng prng)
    {
        int at;
        if (dictionary.Count > 0 && prng.NextInt(2) == 1)
        {
            string word = dictionary[prng.NextInt(dictionary.Count)];
            at = prng.NextInt(trial.Length - word.Length + 1);
            trial.Splice(at, word.Length, word);
        }
        else
        {
            at = prng.NextInt(trial.Length);
            char value = alphabet[prng.NextInt(alphabet.Length)];
            trial.Set(at, value);
        }
        trial.Mark(at, "active");
    }

    /// <summary>Add an input to the table of the corpus: its bytes, with those that pass a check marked,
    /// and the run that made it.</summary>
    private static void ShowInCorpus(TracedGrid kept, string data, IReadOnlyList<Check> checks, int execution, int passed)
    {
        int row = kept.AddRow((kept.Rows + 1).ToString());
        for (int i = 0; i < data.Length; i++)
        {
            kept.SetText(row, i, data[i].ToString());
        }
        kept.Set(row, data.Length, execution);
        foreach (Check check in checks.Take(passed))
        {
            for (int i = check.At; i < check.At + check.Text.Length; i++)
            {
                kept.Mark(row, i, "done");
            }
        }
    }

    /// <summary>Run the program on up to `budget` mutated inputs, stopping at the bug. Return the number
    /// of runs made, the deepest check passed, and the corpus. Without guidance the corpus never
    /// grows.</summary>
    public static (int Runs, int Deepest, List<string> Corpus) Fuzz(string first, IReadOnlyList<Check> checks,
        string alphabet, IReadOnlyList<string> dictionary, bool guided, int budget, Prng prng, TracedText trial,
        TracedGrid coverage, TracedGrid kept, Tracer t)
    {
        int size = first.Length;
        List<string> corpus = [first];
        int deepest = ChecksPassed(first, checks);
        ShowInCorpus(kept, first, checks, 0, deepest);
        for (int branch = 0; branch <= deepest; branch++)
        {
            coverage.Set(0, branch, 0);
            coverage.Mark(0, branch, "done");
        }
        for (int execution = 1; execution <= budget; execution++)
        {
            if (deepest == checks.Count)
            {
                return (execution - 1, deepest, corpus);
            }
            bool skipping = execution > Shown;
            if (execution == Shown + 1)
            {
                t.Note("Most runs reach nothing new and are thrown away. From here on only the runs that reach a "
                    + "new branch are shown");
            }
            if (skipping)
            {
                t.Pause();
            }
            string parent = corpus[prng.NextInt(corpus.Count)];
            trial.Splice(0, size, parent);
            Mutate(trial, alphabet, dictionary, prng);
            string child = trial.ToString();
            int passed = ChecksPassed(child, checks);
            t.Set("checks this run passed", passed);
            if (passed > deepest) // this run reached a branch that no run before it did
            {
                if (skipping)
                {
                    t.Resume();
                    trial.Splice(0, size, child); // show what the skipped steps arrived at
                    t.Set("checks this run passed", passed);
                }
                t.Set("runs", execution);
                for (int branch = deepest + 1; branch <= passed; branch++)
                {
                    coverage.Set(0, branch, execution);
                    coverage.Mark(0, branch, "done");
                }
                deepest = passed;
                if (guided)
                {
                    corpus.Add(child);
                    ShowInCorpus(kept, child, checks, execution, passed);
                }
            }
            t.Resume();
        }
        t.Set("runs", budget);
        return (budget, deepest, corpus);
    }

    /// <summary>A check as a column heading: "[0]=c" for one byte, "[1..3]=afe" for several.</summary>
    private static string Describe(Check check) =>
        check.Text.Length == 1
            ? $"[{check.At}]={check.Text}"
            : $"[{check.At}..{check.At + check.Text.Length - 1}]={check.Text}";

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Check passed");
        t.Legend("active", "Mutated");
        string first = input.GetProperty("first_input").GetString()!;
        List<Check> checks = input.GetProperty("checks").EnumerateArray()
            .Select(c => new Check(c.GetProperty("at").GetInt32(), c.GetProperty("text").GetString()!)).ToList();
        List<string> dictionary = input.GetProperty("dictionary").EnumerateArray().Select(w => w.GetString()!).ToList();
        bool guided = input.GetProperty("guided").GetBoolean();
        int budget = input.GetProperty("budget").GetInt32();
        TracedText trial = t.Text("input", first);
        TracedGrid coverage = t.Table("coverage", ["first reached by run"], ["start", .. checks.Select(Describe)]);
        TracedGrid kept = t.Table("corpus", [], [.. Enumerable.Range(0, first.Length).Select(i => $"byte {i}"), "made by run"]);
        (int runs, int deepest, List<string> corpus) = Fuzz(first, checks, input.GetProperty("alphabet").GetString()!,
            dictionary, guided, budget, new Prng(input.GetProperty("seed").GetUInt64()), trial, coverage, kept, t);
        if (deepest == checks.Count)
        {
            t.Note($"Run {runs} passes every check and reaches the bug. The corpus holds {corpus.Count} "
                + $"input{(corpus.Count > 1 ? "s" : "")}");
        }
        else if (!guided)
        {
            t.Note($"{budget} runs, and check {deepest + 1} never passed. Without coverage feedback every run starts "
                + "again from the first input, so a byte that was right is never kept");
        }
        else if (checks[deepest].Text.Length > 1)
        {
            t.Note($"{budget} runs, and check {deepest + 1} never passed. It compares {checks[deepest].Text.Length} "
                + "bytes at once: getting one of them right reaches no new branch, so nothing is kept to build on");
        }
        else
        {
            t.Note($"The budget of {budget} runs is spent before check {deepest + 1} passed");
        }
    }
}

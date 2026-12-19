// Automated program repair by generate and validate: run the tests and record which lines each one
// executes, rank the lines by how much more often they run in failing tests than in passing ones, then try
// small changes at the most suspicious lines (another operator, a constant moved by one) and keep the first
// changed program that passes every test.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class AutomatedProgramRepair
{
    // The columns of the program table.
    public const int When = 0;
    public const int Result = 1;
    public const int Left = 2;
    public const int Op = 3;
    public const int Right = 4;

    public sealed record Test(int[] Args, int Expect);

    /// <summary>The near relatives of an operator: what a slip of the hand might have typed instead.</summary>
    private static string[] Swaps(string op) => op switch
    {
        "<" => ["<=", ">="],
        "<=" => ["<", ">"],
        ">" => [">=", "<="],
        ">=" => [">", "<"],
        "==" => ["!="],
        "!=" => ["=="],
        "+" => ["-"],
        "-" => ["+"],
        "*" => ["+"],
        _ => [],
    };

    /// <summary>Constants are written as digits, perhaps with a minus sign; anything else names a variable.</summary>
    private static bool IsNumber(string text) => text[0] == '-' || (text[0] >= '0' && text[0] <= '9');

    /// <summary>
    /// Run the program on one input. Each line is [when, result, left, op, right]: it sets `result` to
    /// `left op right`, but only if `when` is empty, names a variable that is not 0, or is "!" and a
    /// variable that is 0. Returns the last value assigned and, for every line, whether it ran.
    /// </summary>
    public static (int Last, bool[] Ran) Execute(string[][] program, string[] names, int[] args)
    {
        var values = new Dictionary<string, int>();
        for (int k = 0; k < names.Length; k++)
        {
            values[names[k]] = args[k];
        }
        int Value(string text) => IsNumber(text) ? int.Parse(text) : values.GetValueOrDefault(text, 0);
        int last = 0;
        bool[] ran = new bool[program.Length];
        for (int at = 0; at < program.Length; at++)
        {
            string[] line = program[at];
            string when = line[When];
            if (when != "" && (when[0] == '!' ? Value(when[1..]) != 0 : Value(when) == 0))
            {
                continue;
            }
            ran[at] = true;
            int left = Value(line[Left]);
            int right = Value(line[Right]);
            last = line[Op] switch
            {
                "+" => left + right,
                "-" => left - right,
                "*" => left * right,
                "<" => left < right ? 1 : 0,
                "<=" => left <= right ? 1 : 0,
                ">" => left > right ? 1 : 0,
                ">=" => left >= right ? 1 : 0,
                "==" => left == right ? 1 : 0,
                _ => left != right ? 1 : 0,
            };
            values[line[Result]] = last;
        }
        return (last, ran);
    }

    /// <summary>
    /// The Tarantula score of a line, in percent: the share of the failing tests that run it, against
    /// that share plus the share of the passing tests that run it. 0 if no failing test runs the line.
    /// </summary>
    public static int Suspiciousness(int failedHere, int failed, int passedHere, int passed)
    {
        if (failedHere == 0)
        {
            return 0;
        }
        if (passedHere == 0)
        {
            return 100;
        }
        return 100 * failedHere * passed / (failedHere * passed + passedHere * failed);
    }

    /// <summary>
    /// Every small change to try on one line, as (column, new text): the operator replaced by each of
    /// its near relatives, then each constant moved up and down by one.
    /// </summary>
    public static List<(int Column, string Text)> PatchesAt(string[] line)
    {
        List<(int Column, string Text)> changes = [.. Swaps(line[Op]).Select(other => (Op, other))];
        foreach (int column in (int[])[Left, Right])
        {
            if (IsNumber(line[column]))
            {
                changes.Add((column, (int.Parse(line[column]) + 1).ToString()));
                changes.Add((column, (int.Parse(line[column]) - 1).ToString()));
            }
        }
        return changes;
    }

    /// <summary>The number of the first test the program fails, or -1 if it passes them all.</summary>
    private static int FirstFailure(string[][] program, string[] names, Test[] tests)
    {
        for (int k = 0; k < tests.Length; k++)
        {
            if (Execute(program, names, tests[k].Args).Last != tests[k].Expect)
            {
                return k;
            }
        }
        return -1;
    }

    /// <summary>Run every test, record the lines it executes, and score each line. Returns the scores.</summary>
    private static int[] Localise(string[][] program, string[] names, Test[] tests, TracedGrid spectrum)
    {
        int failed = 0;
        int[] failedHere = new int[program.Length];
        int[] passedHere = new int[program.Length];
        for (int k = 0; k < tests.Length; k++)
        {
            (int result, bool[] ran) = Execute(program, names, tests[k].Args);
            bool fails = result != tests[k].Expect;
            failed += fails ? 1 : 0;
            spectrum.SetText(0, k, fails ? "fail" : "pass");
            spectrum.Mark(0, k, fails ? "target" : "done");
            for (int at = 0; at < program.Length; at++)
            {
                if (ran[at])
                {
                    spectrum.SetText(at + 1, k, "ran");
                    if (fails)
                    {
                        failedHere[at]++;
                    }
                    else
                    {
                        passedHere[at]++;
                    }
                }
            }
        }
        int[] scores = new int[program.Length];
        for (int at = 0; at < program.Length; at++)
        {
            scores[at] = Suspiciousness(failedHere[at], failed, passedHere[at], tests.Length - failed);
            spectrum.Set(at + 1, tests.Length, scores[at]);
        }
        return scores;
    }

    /// <summary>The lines some failing test runs, most suspicious first; equal scores keep the order of the program.</summary>
    private static List<int> BySuspicion(int[] scores)
    {
        List<int> order = [.. Enumerable.Range(0, scores.Length).Where(at => scores[at] > 0)];
        for (int i = 1; i < order.Count; i++) // insertion sort: stable, and the list is short
        {
            int j = i;
            while (j > 0 && scores[order[j - 1]] < scores[order[j]])
            {
                (order[j - 1], order[j]) = (order[j], order[j - 1]);
                j--;
            }
        }
        return order;
    }

    /// <summary>
    /// Try the changes line by line in order of suspicion; validate each by running the tests. The first
    /// change that passes them all is left in the program and returned as (line, column, new text).
    /// </summary>
    private static (int Line, int Column, string Text)? Repair(string[][] program, string[] names, Test[] tests,
        int[] scores, TracedGrid code, TracedGrid spectrum, TracedGrid tried, Tracer t)
    {
        int attempts = 0;
        foreach (int at in BySuspicion(scores))
        {
            spectrum.Mark(at + 1, tests.Length, "pivot");
            foreach ((int column, string text) in PatchesAt(program[at]))
            {
                string original = program[at][column];
                program[at][column] = text; // make the candidate
                code.SetText(at, column, text);
                code.Mark(at, column, "pivot");
                attempts++;
                int row = tried.AddRow($"{attempts}: line {at + 1}, {original} to {text}");
                int failed = FirstFailure(program, names, tests);
                int last = failed < 0 ? tests.Length - 1 : failed;
                for (int k = 0; k <= last; k++) // a run stops at the first failing test
                {
                    tried.SetText(row, k, k == failed ? "fail" : "pass");
                }
                t.Set("candidates", attempts);
                if (failed < 0)
                {
                    tried.SetText(row, tests.Length, "keep");
                    tried.Mark(row, tests.Length, "path");
                    code.Mark(at, column, "path");
                    return (at, column, text);
                }
                tried.SetText(row, tests.Length, "drop");
                program[at][column] = original; // and put the code back
                code.SetText(at, column, original);
                code.Mark(at, column, "idle");
            }
            spectrum.Mark(at + 1, tests.Length, "visited");
        }
        return null;
    }

    private static string TestLabel(Test test) => $"f({string.Join(", ", test.Args)}) = {test.Expect}";

    private static Test[] TestsOf(JsonElement list) =>
        [.. list.EnumerateArray().Select(item => new Test(
            [.. item.GetProperty("args").EnumerateArray().Select(arg => arg.GetInt32())],
            item.GetProperty("expect").GetInt32()))];

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "Failing");
        t.Legend("done", "Passing");
        t.Legend("pivot", "Being changed");
        t.Legend("visited", "No fix here");
        t.Legend("path", "Patch");
        string[][] given = [.. input.GetProperty("program").EnumerateArray()
            .Select(row => row.EnumerateArray().Select(text => text.GetString()!).ToArray())];
        string[][] program = [.. given.Select(row => row.ToArray())];
        string[] names = [.. input.GetProperty("inputs").EnumerateArray().Select(name => name.GetString()!)];
        Test[] tests = TestsOf(input.GetProperty("tests"));
        Test[] heldOut = TestsOf(input.GetProperty("held_out"));
        List<string> lines = [.. Enumerable.Range(1, program.Length).Select(at => $"line {at}")];
        TracedGrid code = t.Table("program", lines, ["when", "result", "left", "op", "right"]);
        for (int at = 0; at < program.Length; at++)
        {
            for (int column = 0; column < program[at].Length; column++)
            {
                if (program[at][column] != "")
                {
                    code.SetText(at, column, program[at][column]);
                }
            }
        }
        List<string> labels = [.. tests.Select(TestLabel)];
        TracedGrid spectrum = t.Table("spectrum", ["verdict", .. lines], [.. labels, "suspicion"]);
        int[] scores = Localise(program, names, tests, spectrum);
        if (FirstFailure(program, names, tests) < 0)
        {
            t.Note($"The program passes all {tests.Length} tests: there is nothing to repair");
            return;
        }
        t.Note("Lines that failing tests run and passing tests do not are the most suspicious. "
            + "Try small changes there first");
        TracedGrid tried = t.Table("patches", [], [.. labels, "verdict"]);
        (int Line, int Column, string Text)? patch = Repair(program, names, tests, scores, code, spectrum, tried, t);
        if (patch is null)
        {
            t.Note("No single small change passes every test: the fix is outside what this search can try");
            return;
        }
        (int patched, int changed, string replacement) = patch.Value;
        t.Note($"Line {patched + 1} with {given[patched][changed]} changed to {replacement} passes all {tests.Length} tests");
        foreach (Test test in heldOut)
        {
            int result = Execute(program, names, test.Args).Last;
            if (result != test.Expect)
            {
                t.Note($"But on a test that was held back, {TestLabel(test)}, the patched program gives {result}: "
                    + "the patch fits the tests, not the intent");
                return;
            }
        }
        if (heldOut.Length > 0)
        {
            int count = heldOut.Length;
            t.Note($"It also passes the {count} {(count == 1 ? "test" : "tests")} that {(count == 1 ? "was" : "were")} held back");
        }
    }
}

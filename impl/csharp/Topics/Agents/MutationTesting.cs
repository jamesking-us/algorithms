// Mutation testing: to find out how good a test suite is, break the code on purpose and see whether the
// tests notice. Each mutant is the function with one small change: one operator swapped or one constant
// moved by one. A mutant is killed if some test fails on it, and survives if every test still passes; the
// share of mutants killed is the mutation score.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class MutationTesting
{
    private const int Result = 0; // the columns of the program table
    private const int Left = 1;
    private const int Op = 2;
    private const int Right = 3;
    private const int Else = 4;

    public sealed record Test(int[] Args, int Expect);

    /// <summary>The near relatives each operator is swapped for.</summary>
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

    /// <summary>Constants are written as digits, perhaps with a minus sign; anything else names a
    /// variable.</summary>
    private static bool IsNumber(string text) => text[0] == '-' || (text[0] >= '0' && text[0] <= '9');

    private static int Value(string text, Dictionary<string, int> values) =>
        IsNumber(text) ? int.Parse(text) : values[text];

    /// <summary>Run the program on one input. Each line is [result, left, op, right] or, for a choice,
    /// [result, condition, "?", if true, if false]. The value of the last line is returned.</summary>
    public static int Evaluate(string[][] program, IReadOnlyList<string> names, int[] args)
    {
        var values = new Dictionary<string, int>();
        for (int i = 0; i < names.Count; i++)
        {
            values[names[i]] = args[i];
        }
        int last = 0;
        foreach (string[] line in program)
        {
            int left = Value(line[Left], values);
            string op = line[Op];
            if (op == "?")
            {
                last = left != 0 ? Value(line[Right], values) : Value(line[Else], values);
            }
            else
            {
                int right = Value(line[Right], values);
                last = op switch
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
            }
            values[line[Result]] = last;
        }
        return last;
    }

    /// <summary>Every single change to try, as (line, column, new text): each operator replaced by its
    /// near relatives, and each constant moved up and down by one.</summary>
    public static List<(int Line, int Column, string Text)> Mutations(string[][] program)
    {
        var changes = new List<(int Line, int Column, string Text)>();
        for (int at = 0; at < program.Length; at++)
        {
            string[] line = program[at];
            foreach (string other in Swaps(line[Op]))
            {
                changes.Add((at, Op, other));
            }
            for (int column = Left; column < line.Length; column++)
            {
                if (column != Op && IsNumber(line[column]))
                {
                    changes.Add((at, column, (int.Parse(line[column]) + 1).ToString()));
                    changes.Add((at, column, (int.Parse(line[column]) - 1).ToString()));
                }
            }
        }
        return changes;
    }

    /// <summary>The number of the first test the program fails, or -1 if it passes them all.</summary>
    public static int FirstFailure(string[][] program, IReadOnlyList<string> names, IReadOnlyList<Test> tests)
    {
        for (int k = 0; k < tests.Count; k++)
        {
            if (Evaluate(program, names, tests[k].Args) != tests[k].Expect)
            {
                return k;
            }
        }
        return -1;
    }

    /// <summary>Run the suite on every mutant. Return how many were killed and how many there
    /// were.</summary>
    public static (int Killed, int Total) MutationScore(string[][] program, IReadOnlyList<string> names,
        IReadOnlyList<Test> tests, TracedGrid code, TracedGrid results, Tracer t)
    {
        int killed = 0;
        var changes = Mutations(program);
        for (int number = 0; number < changes.Count; number++)
        {
            var (at, column, text) = changes[number];
            string original = program[at][column];
            program[at][column] = text; // make the mutant
            code.SetText(at, column, text);
            code.Mark(at, column, "pivot");
            int row = results.AddRow($"{number + 1}: line {at + 1}, {original} to {text}");
            int failed = FirstFailure(program, names, tests);
            int last = failed < 0 ? tests.Count - 1 : failed;
            for (int k = 0; k <= last; k++) // a run stops at the first failing test
            {
                results.SetText(row, k, k == failed ? "fail" : "pass");
            }
            if (failed >= 0)
            {
                killed++;
                results.SetText(row, tests.Count, "dead");
                results.Mark(row, tests.Count, "done");
            }
            else
            {
                results.SetText(row, tests.Count, "live");
                results.Mark(row, tests.Count, "rejected");
            }
            program[at][column] = original; // and put the code back
            code.SetText(at, column, original);
            code.Mark(at, column, "idle");
            t.Set("killed", $"{killed} of {number + 1}");
        }
        return (killed, changes.Count);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Killed");
        t.Legend("rejected", "Survived");
        t.Legend("pivot", "Mutated");
        string[][] program = input.GetProperty("program").EnumerateArray()
            .Select(line => line.EnumerateArray().Select(cell => cell.GetString()!).ToArray()).ToArray();
        var names = input.GetProperty("inputs").EnumerateArray().Select(x => x.GetString()!).ToList();
        var tests = input.GetProperty("tests").EnumerateArray()
            .Select(test => new Test(test.GetProperty("args").EnumerateArray().Select(a => a.GetInt32()).ToArray(),
                test.GetProperty("expect").GetInt32()))
            .ToList();
        TracedGrid code = t.Table("program", Enumerable.Range(1, program.Length).Select(at => at.ToString()).ToList(),
            ["result", "left", "op", "right", "else"]);
        for (int at = 0; at < program.Length; at++)
        {
            for (int column = 0; column < program[at].Length; column++)
            {
                code.SetText(at, column, program[at][column]);
            }
        }
        var labels = tests.Select(test => $"f({string.Join(", ", test.Args)}) = {test.Expect}").ToList();
        TracedGrid results = t.Table("mutants", [], labels.Append("verdict").ToList());
        int failed = FirstFailure(program, names, tests);
        if (failed >= 0)
        {
            t.Note($"The unchanged program fails test {failed + 1} ({labels[failed]}): "
                + "the suite must pass before mutants mean anything");
            return;
        }
        t.Note($"The unchanged program passes all {tests.Count} tests. Now change it, one small thing at a time");
        var (killed, total) = MutationScore(program, names, tests, code, results, t);
        if (total == 0)
        {
            t.Note("There is nothing to mutate in this program");
        }
        else if (killed == total)
        {
            t.Note($"All {total} mutants are killed: every small change to the code makes some test fail");
        }
        else
        {
            int alive = total - killed;
            t.Note($"Mutation score {killed} of {total}: {alive} {(alive == 1 ? "mutant survives" : "mutants survive")}, "
                + $"so the tests would not notice {(alive == 1 ? "that change" : "those changes")} to the code");
        }
    }
}

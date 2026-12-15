// Merge queue: branches written side by side by different agents are merged into main one at a time.
// The queue takes the branch at its head, rebases it on the current main (a conflict if it changes a
// line that main changed after the branch was cut), runs the tests on the rebased result, and merges
// it or sends it back. The agents and the test suite are stand-ins: a branch is a list of line ranges,
// and its test outcome is given by the input.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class MergeQueue
{
    private const int Base = 0, Tries = 1, State = 2; // the columns of the branches table

    /// <summary>One range of lines a branch changes, lines counted from 1.</summary>
    public sealed record Change(int File, int Lo, int Hi);

    /// <summary>Process the queue until it is empty. Branches are numbered from 1; changes[b - 1] lists what
    /// branch b changes. tests[b - 1] is "pass" or "fail" for the branch on its own, and breaksWith[b - 1]
    /// names a branch whose presence on main makes this branch's tests fail the first time (0 for none). A
    /// branch that is sent back returns to the end of the queue once if resubmit is set. Return the branches
    /// in the order they were merged, and the final state of every branch: "main" or "out".</summary>
    public static (int[] Order, string[] State) Process(TracedGrid main, TracedGrid board, TracedQueue queue, TracedList merged,
        Tracer t, IReadOnlyList<string> files, IReadOnlyList<IReadOnlyList<Change>> changes, IReadOnlyList<string> tests,
        IReadOnlyList<int> breaksWith, bool resubmit)
    {
        int n = changes.Count;
        int version = 0; // the number of merges main has had
        int[] mergedAt = new int[n + 1]; // the version of main each branch made, 0 while it is not merged
        int[] cutFrom = new int[n + 1]; // the version of main each branch was cut from
        int[] tries = new int[n + 1];
        string[] state = Enumerable.Repeat("wait", n).ToArray();
        int runs = 0;
        t.Set("main version", version);
        for (int b = 1; b <= n; b++)
        {
            queue.Push(b);
            board.Set(b - 1, Base, 0);
            board.SetText(b - 1, State, "wait");
        }
        while (!queue.IsEmpty)
        {
            int b = queue.Pop();
            tries[b]++;
            board.Set(b - 1, Tries, tries[b]);
            board.Mark(b - 1, State, "active");
            // Rebase on main: every line the branch changes must be as it was when the branch was cut.
            int clash = 0;
            foreach (Change change in changes[b - 1])
            {
                int line = change.Lo;
                while (line <= change.Hi && clash == 0)
                {
                    int owner = main.Get(change.File, line - 1);
                    if (owner != 0 && mergedAt[owner] > cutFrom[b])
                    {
                        clash = owner;
                        t.Note($"Merge conflict: B{b} changes line {line} of {files[change.File]}, which B{owner} changed on main after B{b} was cut");
                    }
                    line++;
                }
                if (clash != 0)
                {
                    break;
                }
            }
            bool passed = false;
            if (clash == 0) // the quality gate: the tests run on the branch as rebased, not as written
            {
                runs++;
                t.Set("test runs", runs);
                int other = breaksWith[b - 1];
                if (tests[b - 1] != "pass")
                {
                    t.Note($"The tests of B{b} fail");
                }
                else if (other != 0 && mergedAt[other] > 0 && tries[b] == 1)
                {
                    t.Note($"B{b} passed its tests on its own, but on top of B{other} they fail: only testing the rebased result shows it");
                }
                else
                {
                    passed = true;
                }
            }
            if (passed)
            {
                version++;
                mergedAt[b] = version;
                foreach (Change change in changes[b - 1])
                {
                    for (int line = change.Lo; line <= change.Hi; line++)
                    {
                        main.Set(change.File, line - 1, b);
                    }
                }
                merged.Append(b);
                t.Set("main version", version);
                state[b - 1] = "main";
                board.SetText(b - 1, State, "main");
                board.Mark(b - 1, State, "done");
            }
            else if (resubmit && tries[b] == 1) // back to its agent, which redoes the work on today's main
            {
                cutFrom[b] = version;
                board.Set(b - 1, Base, version);
                board.SetText(b - 1, State, "back");
                board.Mark(b - 1, State, "frontier");
                queue.Push(b);
            }
            else
            {
                state[b - 1] = "out";
                board.SetText(b - 1, State, "out");
                board.Mark(b - 1, State, "rejected");
            }
        }
        return (merged.ToArray(), state);
    }

    /// <summary>A branch and what it changes, as a row heading: "B2: api.py 4-7".</summary>
    private static string Describe(int b, IReadOnlyList<Change> changes, IReadOnlyList<string> files) =>
        $"B{b}: " + string.Join(", ", changes.Select(change => $"{files[change.File]} {change.Lo}-{change.Hi}"));

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "At the head of the queue");
        t.Legend("done", "Merged");
        t.Legend("frontier", "Sent back");
        t.Legend("rejected", "Dropped");
        var files = input.GetProperty("files").EnumerateArray().Select(file => file.GetString()!).ToList();
        var branches = input.GetProperty("branches").EnumerateArray().ToList();
        int n = branches.Count;
        var changes = branches.Select(branch => (IReadOnlyList<Change>)branch.GetProperty("changes").EnumerateArray()
            .Select(change => new Change(change[0].GetInt32(), change[1].GetInt32(), change[2].GetInt32())).ToList()).ToList();
        TracedGrid main = t.Table("main", files, Enumerable.Range(1, input.GetProperty("lines").GetInt32()).Select(line => line.ToString()).ToList());
        TracedGrid board = t.Table("branches", Enumerable.Range(0, n).Select(b => Describe(b + 1, changes[b], files)).ToList(),
            ["base", "tries", "state"]);
        TracedQueue queue = t.Queue("queue");
        TracedList merged = t.List("merged");
        (int[] order, _) = Process(main, board, queue, merged, t, files, changes,
            branches.Select(branch => branch.GetProperty("tests").GetString()!).ToList(),
            branches.Select(branch => branch.GetProperty("breaks_with").GetInt32()).ToList(),
            input.GetProperty("resubmit").GetBoolean());
        int turns = 0;
        for (int b = 0; b < n; b++)
        {
            turns += board.Value(b, Tries);
        }
        t.Note($"{order.Length} of {n} branches are on main, after {turns} turns at the head of the queue");
    }
}

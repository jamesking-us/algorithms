// Bisecting a commit history: a test passed on an old commit and fails on the newest one, so some commit
// in between broke it. Binary search finds it: test the commit in the middle of the range still in doubt,
// and whichever way it goes, half of the range is settled. Commits that cannot be tested are skipped, and
// the answer is then a range. The test is a stand-in: a rule that fails from the breaking commit on.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class GitBisect
{
    private const int Verdict = 0; // the rows of the history: what the test said, and which test it was
    private const int Order = 1;

    /// <summary>Stand-in for checking out a commit and running the test: "pass", "fail", or "skip" when
    /// the commit does not build. On a commit listed as flaky the test gives the wrong verdict.</summary>
    public static string RunTest(int commit, int firstBad, IReadOnlyList<int> untestable, IReadOnlyList<int> flaky)
    {
        if (untestable.Contains(commit))
        {
            return "skip";
        }
        bool broken = commit >= firstBad;
        if (flaky.Contains(commit))
        {
            broken = !broken;
        }
        return broken ? "fail" : "pass";
    }

    /// <summary>The commit to test next: the one nearest the middle of the range that has not been
    /// skipped, or -1 if every commit strictly between `good` and `bad` has been.</summary>
    public static int Pick(int good, int bad, bool[] skipped)
    {
        int middle = (good + bad) / 2;
        for (int step = 0; step < bad - good; step++)
        {
            foreach (int commit in new[] { middle - step, middle + step })
            {
                if (good < commit && commit < bad && !skipped[commit])
                {
                    return commit;
                }
            }
        }
        return -1;
    }

    /// <summary>Search between commit 0, known to be good, and the last commit, known to be bad. Return
    /// (good, bad, tests run): the first bad commit is one of good + 1 .. bad.</summary>
    public static (int Good, int Bad, int Tests) Bisect(TracedGrid history, int commits, int firstBad,
        IReadOnlyList<int> untestable, IReadOnlyList<int> flaky, Tracer t)
    {
        int good = 0;
        int bad = commits - 1;
        bool[] skipped = new bool[commits];
        int tests = 0;
        history.SetText(Verdict, good, "pass");
        history.Mark(Verdict, good, "done");
        history.SetText(Verdict, bad, "fail");
        history.Mark(Verdict, bad, "path");
        t.Set("in doubt", bad - good);
        while (true)
        {
            int commit = Pick(good, bad, skipped);
            if (commit == -1)
            {
                break;
            }
            history.Mark(Verdict, commit, "active");
            string verdict = RunTest(commit, firstBad, untestable, flaky);
            tests++;
            t.Set("tests run", tests);
            history.Set(Order, commit, tests);
            history.SetText(Verdict, commit, verdict);
            if (verdict == "skip")
            {
                skipped[commit] = true;
                history.Mark(Verdict, commit, "visited");
            }
            else if (verdict == "pass") // everything up to here is good
            {
                for (int c = good + 1; c <= commit; c++)
                {
                    history.Mark(Verdict, c, "done");
                }
                good = commit;
            }
            else // everything from here on is bad
            {
                for (int c = commit; c < bad; c++)
                {
                    history.Mark(Verdict, c, "path");
                }
                bad = commit;
            }
            t.Set("in doubt", bad - good);
        }
        return (good, bad, tests);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Good");
        t.Legend("path", "Bad");
        t.Legend("active", "Being tested");
        t.Legend("visited", "Cannot be tested");
        t.Legend("target", "First bad commit");
        t.Legend("pivot", "The commit that really broke it");
        int commits = input.GetProperty("commits").GetInt32();
        int firstBad = input.GetProperty("first_bad").GetInt32();
        List<int> untestable = input.GetProperty("untestable").EnumerateArray().Select(c => c.GetInt32()).ToList();
        List<int> flaky = input.GetProperty("flaky").EnumerateArray().Select(c => c.GetInt32()).ToList();
        TracedGrid history = t.Table("history", ["verdict", "test number"],
            Enumerable.Range(1, commits).Select(c => $"c{c}").ToList());
        (int good, int bad, int tests) = Bisect(history, commits, firstBad, untestable, flaky, t);
        for (int c = good + 1; c <= bad; c++)
        {
            history.Mark(Verdict, c, "target");
        }
        if (bad - good > 1)
        {
            t.Note($"The first bad commit is one of c{good + 2} to c{bad + 1}. The others in that range cannot be "
                + $"tested, so {tests} tests narrow the search to {bad - good} commits and no further");
        }
        else if (bad == firstBad)
        {
            t.Note($"c{bad + 1} is the first bad commit, found with {tests} tests. Testing the commits one at a "
                + $"time from c2 would have taken {firstBad}");
        }
        else
        {
            history.Mark(Verdict, firstBad, "pivot");
            t.Note($"The search reports c{bad + 1}, but the change that broke the test is in c{firstBad + 1}. "
                + "One wrong verdict threw away the half that held it, and no later test looks there again");
        }
    }
}

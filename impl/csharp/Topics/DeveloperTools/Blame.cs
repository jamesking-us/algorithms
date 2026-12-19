// Line blame: for every line of a file as it is now, find the commit that introduced it. Walk the
// history backwards. At each commit, line the file up with its parent's version: a line that the parent
// already has is passed on to the parent, at whatever position it has there, and a line with no partner
// was introduced by this commit and is settled. A commit can be ignored, as one that only reformats: the
// lines it changed are then passed on by position, so the blame falls on whoever wrote them before.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class Blame
{
    /// <summary>Line `fresh` up with `old` along a longest common subsequence. Return, for each line of
    /// `fresh`, the line of `old` it is matched with, or -1 if it is not in `old`.</summary>
    public static int[] Align(IReadOnlyList<string> old, IReadOnlyList<string> fresh)
    {
        int n = old.Count;
        int m = fresh.Count;
        var longest = new int[n + 1, m + 1]; // longest[i, j]: the most lines old[i..] and fresh[j..] share
        for (int i = n - 1; i >= 0; i--)
        {
            for (int j = m - 1; j >= 0; j--)
            {
                if (old[i] == fresh[j])
                {
                    longest[i, j] = longest[i + 1, j + 1] + 1;
                }
                else
                {
                    longest[i, j] = Math.Max(longest[i + 1, j], longest[i, j + 1]);
                }
            }
        }
        var match = new int[m];
        Array.Fill(match, -1);
        int a = 0;
        int b = 0;
        while (a < n && b < m)
        {
            if (old[a] == fresh[b])
            {
                match[b] = a;
                a++;
                b++;
            }
            else if (longest[a + 1, b] >= longest[a, b + 1])
            {
                a++;
            }
            else
            {
                b++;
            }
        }
        return match;
    }

    /// <summary>For an ignored commit: where a run of lines replaced a run of the same length, pair them
    /// off in order, so that each changed line leads to the line it was before. Other runs stay
    /// unmatched.</summary>
    public static int[] ByPosition(int[] match, int oldCount)
    {
        int[] paired = [.. match];
        int before = -1; // the last old line matched so far
        int j = 0;
        while (j < match.Length)
        {
            if (match[j] >= 0)
            {
                before = match[j];
                j++;
                continue;
            }
            int end = j;
            while (end < match.Length && match[end] < 0)
            {
                end++;
            }
            int after = end < match.Length ? match[end] : oldCount;
            if (after - before - 1 == end - j)
            {
                for (int k = j; k < end; k++)
                {
                    paired[k] = before + 1 + (k - j);
                }
            }
            j = end;
        }
        return paired;
    }

    /// <summary>Return, for each line of the last version, the number of the commit that introduced
    /// it.</summary>
    public static int[] Annotate(IReadOnlyList<List<string>> versions, IReadOnlyList<string> names,
        IReadOnlyList<bool> ignored, TracedGrid table, Tracer t)
    {
        int last = versions.Count - 1;
        int lines = versions[last].Count;
        int[] at = Enumerable.Range(0, lines).ToArray(); // where each line is in the version being looked at, or -1 once it is settled
        var owner = new int[lines];
        Array.Fill(owner, -1);
        int unsettled = lines;
        for (int c = last; c >= 0; c--)
        {
            if (unsettled == 0)
            {
                break;
            }
            t.Set("commit", names[c]);
            int[] match = []; // for each line of this version, its line in the parent's version, or -1
            int[] through = match; // the same, after pairing off what an ignored commit changed
            if (c > 0)
            {
                match = Align(versions[c - 1], versions[c]);
                through = ignored[c] ? ByPosition(match, versions[c - 1].Count) : match;
                int same = match.Count(line => line >= 0);
                t.Note($"The diff of {names[c]} against {names[c - 1]}: {same} lines kept, {match.Length - same} added, "
                    + $"{versions[c - 1].Count - same} removed" + (ignored[c] ? ". This commit is ignored" : ""));
            }
            for (int row = 0; row < lines; row++)
            {
                if (at[row] < 0)
                {
                    continue;
                }
                table.Set(row, c, at[row] + 1);
                if (c > 0 && through[at[row]] >= 0)
                {
                    table.Mark(row, c, match[at[row]] >= 0 ? "frontier" : "visited");
                    at[row] = through[at[row]]; // the parent has this line: the question passes to the parent
                }
                else
                {
                    table.Mark(row, c, "done"); // no earlier version has it: this commit introduced the line
                    owner[row] = c;
                    at[row] = -1;
                    unsettled--;
                }
            }
            t.Set("lines not settled", unsettled);
        }
        return owner;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "The parent has this line too: look there");
        t.Legend("done", "Introduced here: this commit is blamed");
        t.Legend("visited", "Changed by an ignored commit: passed on by position");
        List<JsonElement> commits = input.GetProperty("commits").EnumerateArray().ToList();
        List<string> names = commits.Select(commit => commit.GetProperty("name").GetString()!).ToList();
        List<List<string>> versions = commits
            .Select(commit => commit.GetProperty("lines").EnumerateArray().Select(line => line.GetString()!).ToList())
            .ToList();
        List<string> ignore = input.GetProperty("ignore").EnumerateArray().Select(name => name.GetString()!).ToList();
        List<bool> ignored = names.Select(name => ignore.Contains(name)).ToList();
        TracedGrid table = t.Table("history of each line", versions[^1], names);
        int[] owner = Annotate(versions, names, ignored, table, t);
        var counts = new int[names.Count];
        foreach (int c in owner)
        {
            counts[c]++;
        }
        string tally = string.Join(", ", names.Select((name, c) => $"{name} {counts[c]}").Where((_, c) => counts[c] > 0));
        if (ignored.Contains(true))
        {
            string skipped = string.Join(", ", names.Where((_, c) => ignored[c]));
            t.Note($"With {skipped} ignored, the lines it only changed lead back to the commits that wrote them. "
                + $"Lines blamed: {tally}");
        }
        else
        {
            t.Note($"Lines blamed: {tally}. Each line is blamed on the last commit that changed it, whatever the "
                + "change was");
        }
    }
}

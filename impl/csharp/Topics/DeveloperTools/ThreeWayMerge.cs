// Three-way merge: two people (or two agents) each changed their own copy of a file, and the version
// both started from, the base, is still known. Line each copy up with the base, then walk the three
// together. Where all three agree the line is kept. Between such lines lies a region that someone changed:
// if only one side changed it, take that side; if both made the same change, take it once; if they differ,
// it is a conflict that the merge cannot decide. Every letter here stands for one line of the file.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class ThreeWayMerge
{
    /// <summary>Line `side` up with `baseLines` along a longest common subsequence. Return, for each line
    /// of the base, the line of `side` it is matched with, or -1 if the side changed or deleted it.</summary>
    public static int[] Align(string baseLines, string side)
    {
        int n = baseLines.Length;
        int m = side.Length;
        int[,] longest = new int[n + 1, m + 1]; // longest[i, j]: the most lines baseLines[i..] and side[j..] share
        for (int i = n - 1; i >= 0; i--)
        {
            for (int j = m - 1; j >= 0; j--)
            {
                if (baseLines[i] == side[j])
                {
                    longest[i, j] = longest[i + 1, j + 1] + 1;
                }
                else
                {
                    longest[i, j] = Math.Max(longest[i + 1, j], longest[i, j + 1]);
                }
            }
        }
        int[] match = new int[n];
        Array.Fill(match, -1);
        int a = 0;
        int b = 0;
        while (a < n && b < m)
        {
            if (baseLines[a] == side[b])
            {
                match[a] = b;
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

    /// <summary>A region as it is named in a caption.</summary>
    private static string Show(string lines) => lines.Length > 0 ? lines : "nothing";

    /// <summary>Merge the changes of both sides into `merged`. Return the number of conflicts.</summary>
    public static int Merge(TracedText baseText, TracedText ours, TracedText theirs, TracedText merged, Tracer t)
    {
        string baseLines = baseText.ToString();
        string ourLines = ours.ToString();
        string theirLines = theirs.ToString();
        int[] inOurs = Align(baseLines, ourLines);
        int[] inTheirs = Align(baseLines, theirLines);
        int n = baseLines.Length;
        for (int i = 0; i < n; i++) // a base line that both sides kept is stable: the walk synchronises on these
        {
            if (inOurs[i] >= 0 && inTheirs[i] >= 0)
            {
                baseText.Mark(i, "visited");
                ours.Mark(inOurs[i], "visited");
                theirs.Mark(inTheirs[i], "visited");
            }
        }
        int conflicts = 0;
        int b = 0; // how far the walk has come in the base, in ours and in theirs
        int o = 0;
        int th = 0;
        while (b < n || o < ourLines.Length || th < theirLines.Length)
        {
            // The region runs up to the next stable line; if that line is next in all three, the region
            // is instead the run of stable lines that starts there.
            int end = b;
            while (end < n && (inOurs[end] < 0 || inTheirs[end] < 0))
            {
                end++;
            }
            int ourEnd = end < n ? inOurs[end] : ourLines.Length;
            int theirEnd = end < n ? inTheirs[end] : theirLines.Length;
            bool stable = end == b && ourEnd == o && theirEnd == th;
            if (stable)
            {
                while (end < n && inOurs[end] == ourEnd && inTheirs[end] == theirEnd)
                {
                    end++;
                    ourEnd++;
                    theirEnd++;
                }
            }
            baseText.Range("region", b, end - 1);
            ours.Range("region", o, ourEnd - 1);
            theirs.Range("region", th, theirEnd - 1);
            string was = baseLines[b..end];
            string mine = ourLines[o..ourEnd];
            string yours = theirLines[th..theirEnd];
            string taken = was; // what goes into the merged file for this region
            string state = "";
            if (stable)
            {
                // nothing changed here
            }
            else if (mine == yours)
            {
                taken = mine;
                state = "done";
                t.Note($"Both sides turned {Show(was)} into {Show(mine)}: the same change, taken once");
            }
            else if (mine == was)
            {
                taken = yours;
                state = "path";
                t.Note($"Only theirs changed this region, {Show(was)} into {Show(yours)}: take theirs");
            }
            else if (yours == was)
            {
                taken = mine;
                state = "frontier";
                t.Note($"Only ours changed this region, {Show(was)} into {Show(mine)}: take ours");
            }
            else
            {
                conflicts++;
                taken = "<" + mine + "|" + yours + ">";
                state = "target";
                t.Set("conflicts", conflicts);
                t.Note($"Conflict: the base had {Show(was)}, ours has {Show(mine)} and theirs has {Show(yours)}. "
                    + "Both are written out between markers for someone to choose");
            }
            int at = merged.Length;
            if (taken != "")
            {
                merged.Append(taken);
            }
            if (state != "")
            {
                for (int k = at; k < merged.Length; k++)
                {
                    merged.Mark(k, state);
                }
            }
            b = end;
            o = ourEnd;
            th = theirEnd;
        }
        baseText.Range("region", 0, -1);
        ours.Range("region", 0, -1);
        theirs.Range("region", 0, -1);
        return conflicts;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("visited", "Stable: the same line in all three");
        t.Legend("frontier", "Taken from ours");
        t.Legend("path", "Taken from theirs");
        t.Legend("done", "Same change on both sides");
        t.Legend("target", "Conflict");
        TracedText ours = t.Text("ours", input.GetProperty("ours").GetString()!);
        TracedText baseText = t.Text("base", input.GetProperty("base").GetString()!);
        TracedText theirs = t.Text("theirs", input.GetProperty("theirs").GetString()!);
        TracedText merged = t.Text("merged", "");
        t.Set("conflicts", 0);
        int conflicts = Merge(baseText, ours, theirs, merged, t);
        if (conflicts == 0)
        {
            t.Note($"A clean merge: {merged} holds every change from both sides");
        }
        else
        {
            t.Note($"The merge stops with {conflicts} conflict{(conflicts > 1 ? "s" : "")} left to resolve by hand");
        }
    }
}

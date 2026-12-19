// Rebasing: move a branch so that it starts from another commit. Find the merge base, the nearest
// commit both lines of history share, by walking back through parents. Then replay each commit of the
// branch on top of the new base, oldest first: the change a commit made to its parent is applied to the new
// tip as a three-way merge, and the result is a new commit with a new parent and so a new id. A commit
// whose change is already there is dropped, and a conflict stops the replay. Merging the same two tips
// instead makes one commit with two parents and rewrites nothing. Every letter stands for one line.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class Rebase
{
    /// <summary>32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32
    /// bits.</summary>
    public static uint Fnv1a(string text)
    {
        uint h = 2166136261;
        foreach (char ch in text)
        {
            h ^= ch;
            h = unchecked(h * 16777619); // unsigned arithmetic keeps the low 32 bits
        }
        return h;
    }

    /// <summary>A 32-bit hash folded to 16 bits by xoring its halves, as four hexadecimal
    /// digits.</summary>
    public static string Hex4(uint h)
    {
        int folded = (int)((h >> 16) ^ (h % 65536));
        const string digits = "0123456789abcdef";
        string result = "";
        for (int shift = 12; shift >= 0; shift -= 4)
        {
            result += digits[(folded >> shift) % 16];
        }
        return result;
    }

    /// <summary>Commits, each with one parent (-1 for the first), the file as it is at that commit, and
    /// an id that is the hash of the parent's id, the file and the message. A merge commit has a second
    /// parent.</summary>
    public sealed class History
    {
        public List<string> Names { get; } = [];
        public List<int> Parent { get; } = [];
        public List<int> Other { get; } = []; // the second parent of a merge commit, or -1
        public List<string> Files { get; } = [];
        public List<string> Ids { get; } = [];
        public TracedGraph? Picture { get; set; }

        public int Add(string name, int parent, string file, string message, int other = -1)
        {
            string above = parent >= 0 ? Ids[parent] : "";
            if (other >= 0)
            {
                above += "+" + Ids[other];
            }
            Names.Add(name);
            Parent.Add(parent);
            Other.Add(other);
            Files.Add(file);
            Ids.Add(Hex4(Fnv1a(above + "|" + file + "|" + message)));
            return Names.Count - 1;
        }

        public void Mark(int commit, string state) => Picture?.MarkNode(commit, state);
    }

    /// <summary>Line `side` up with `base` along a longest common subsequence. Return, for each line of
    /// the base, the line of `side` it is matched with, or -1 if the side changed or deleted it.</summary>
    public static int[] Align(string @base, string side)
    {
        int n = @base.Length;
        int m = side.Length;
        var longest = new int[n + 1, m + 1]; // longest[i, j]: the most lines base[i..] and side[j..] share
        for (int i = n - 1; i >= 0; i--)
        {
            for (int j = m - 1; j >= 0; j--)
            {
                if (@base[i] == side[j])
                {
                    longest[i, j] = longest[i + 1, j + 1] + 1;
                }
                else
                {
                    longest[i, j] = Math.Max(longest[i + 1, j], longest[i, j + 1]);
                }
            }
        }
        var match = new int[n];
        Array.Fill(match, -1);
        int a = 0;
        int b = 0;
        while (a < n && b < m)
        {
            if (@base[a] == side[b])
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

    /// <summary>A run of lines as it is named in a caption.</summary>
    private static string Show(string lines) => lines == "" ? "nothing" : lines;

    /// <summary>Apply to `tip` the change that turns `before` into `after`: a three-way merge whose base
    /// is `before`. Return how many regions of the tip were changed, or -1 at a conflict.</summary>
    public static int Replay(TracedText before, TracedText after, TracedText tip, Tracer t)
    {
        string @base = before.ToString();
        string theirs = after.ToString();
        string ours = tip.ToString();
        int[] inOurs = Align(@base, ours);
        int[] inTheirs = Align(@base, theirs);
        int n = @base.Length;
        int b = 0; // how far the walk has come in the base, in the tip and in the commit
        int o = 0;
        int th = 0;
        int shift = 0; // how much longer the tip has grown through the regions already applied
        int applied = 0;
        while (b < n || o < ours.Length || th < theirs.Length)
        {
            int end = b;
            while (end < n && (inOurs[end] < 0 || inTheirs[end] < 0))
            {
                end++;
            }
            int ourEnd = end < n ? inOurs[end] : ours.Length;
            int theirEnd = end < n ? inTheirs[end] : theirs.Length;
            if (end == b && ourEnd == o && theirEnd == th) // a line all three have: step over it
            {
                b++;
                o++;
                th++;
                continue;
            }
            string was = @base[b..end];
            string mine = ours[o..ourEnd];
            string changed = theirs[th..theirEnd];
            if (changed != was) // the commit changed this region
            {
                for (int k = th; k < theirEnd; k++)
                {
                    after.Mark(k, "frontier");
                }
                if (mine == was)
                {
                    tip.Splice(o + shift, ourEnd - o, changed);
                    for (int k = 0; k < changed.Length; k++)
                    {
                        tip.Mark(o + shift + k, "done");
                    }
                    shift += changed.Length - (ourEnd - o);
                    applied++;
                }
                else if (mine != changed)
                {
                    for (int k = o + shift; k < ourEnd + shift; k++)
                    {
                        tip.Mark(k, "target");
                    }
                    t.Note($"Conflict: the commit turns {Show(was)} into {Show(changed)}, but the new base has "
                        + $"{Show(mine)} there");
                    return -1;
                }
            }
            b = end;
            o = ourEnd;
            th = theirEnd;
        }
        return applied;
    }

    /// <summary>The nearest commit that both `a` and `b` descend from: mark every ancestor of `a`, then
    /// walk back from `b` to the first marked commit.</summary>
    public static int MergeBase(History h, int a, int b)
    {
        var seen = new bool[h.Names.Count];
        int c = a;
        while (c >= 0)
        {
            seen[c] = true;
            h.Mark(c, "visited");
            c = h.Parent[c];
        }
        c = b;
        while (c >= 0 && !seen[c])
        {
            h.Mark(c, "frontier");
            c = h.Parent[c];
        }
        if (c >= 0)
        {
            h.Mark(c, "pivot");
        }
        return c;
    }

    /// <summary>Show another version of the file on a strip.</summary>
    private static void Load(TracedText strip, string file) => strip.Splice(0, strip.Length, file);

    /// <summary>Replay the commits that `branch` has and `onto` has not on top of `onto`. Return the new
    /// tip of the branch, or -1 if the replay stopped at a conflict.</summary>
    public static int RebaseOnto(History h, int branch, int onto, TracedText before, TracedText after, TracedText tip,
        Tracer t)
    {
        int @base = MergeBase(h, onto, branch);
        t.Set("merge base", @base >= 0 ? h.Names[@base] : "none");
        if (@base == onto)
        {
            t.Note($"{h.Names[branch]} already starts from {h.Names[onto]}: there is nothing to replay");
            return branch;
        }
        List<int> todo = []; // the commits to replay, oldest first
        for (int c = branch; c != @base; c = h.Parent[c])
        {
            todo.Insert(0, c);
        }
        int at = onto;
        foreach (int c in todo)
        {
            h.Mark(c, "active");
            t.Set("replaying", h.Names[c]);
            Load(before, h.Parent[c] >= 0 ? h.Files[h.Parent[c]] : "");
            Load(after, h.Files[c]);
            int applied = Replay(before, after, tip, t);
            if (applied < 0)
            {
                h.Mark(c, "target");
                return -1;
            }
            if (applied == 0)
            {
                h.Mark(c, "tree");
                t.Note($"The change of {h.Names[c]} is already in the new base: it is dropped");
                continue;
            }
            at = h.Add(h.Names[c] + "'", at, tip.ToString(), h.Names[c]);
            h.Mark(at, "done");
            h.Mark(c, "path");
            t.Note($"{h.Names[at]} makes the change of {h.Names[c]} on a new parent, so it is a new commit: "
                + $"id {h.Ids[at]}, where {h.Names[c]} is {h.Ids[c]}");
        }
        return at;
    }

    /// <summary>Merge `branch` into `onto`: one three-way merge of the two tips with the merge base as
    /// the base. Return the merge commit, or -1 at a conflict.</summary>
    public static int Merge(History h, int branch, int onto, TracedText before, TracedText after, TracedText tip,
        Tracer t)
    {
        int @base = MergeBase(h, onto, branch);
        t.Set("merge base", @base >= 0 ? h.Names[@base] : "none");
        if (@base == onto || @base == branch)
        {
            t.Note("One tip is an ancestor of the other: there is nothing to merge");
            return @base == onto ? branch : onto;
        }
        Load(before, @base >= 0 ? h.Files[@base] : "");
        Load(after, h.Files[branch]);
        if (Replay(before, after, tip, t) < 0)
        {
            h.Mark(branch, "target");
            return -1;
        }
        int made = h.Add("m", onto, tip.ToString(), "merge", branch);
        h.Mark(made, "done");
        return made;
    }

    /// <summary>The history as a picture: the line that leads to `onto`, and anything made by the run,
    /// in one row, and the other commits in a row below; a commit sits one column to the right of its
    /// parent.</summary>
    private static JsonElement Drawing(History h, int onto, int firstNew)
    {
        int count = h.Names.Count;
        var upper = new bool[count];
        for (int k = firstNew; k < count; k++)
        {
            upper[k] = true;
        }
        for (int c = onto; c >= 0; c = h.Parent[c])
        {
            upper[c] = true;
        }
        var column = new int[count];
        int columns = 1;
        for (int k = 0; k < count; k++)
        {
            if (h.Parent[k] >= 0)
            {
                column[k] = column[h.Parent[k]] + 1;
            }
            columns = Math.Max(columns, column[k] + 1);
        }
        var nodes = new List<object>();
        var edges = new List<int[]>();
        for (int k = 0; k < count; k++)
        {
            nodes.Add(new { label = h.Names[k], x = (2.0 * column[k] + 1) / (2.0 * columns), y = upper[k] ? 0.25 : 0.8 });
            if (h.Parent[k] >= 0)
            {
                edges.Add([k, h.Parent[k]]);
            }
            if (h.Other[k] >= 0)
            {
                edges.Add([k, h.Other[k]]);
            }
        }
        return JsonSerializer.SerializeToElement(new { directed = true, nodes, edges });
    }

    private static History Read(JsonElement input)
    {
        var h = new History();
        foreach (JsonElement commit in input.GetProperty("commits").EnumerateArray())
        {
            string above = commit.GetProperty("parent").GetString()!;
            string name = commit.GetProperty("name").GetString()!;
            h.Add(name, above == "" ? -1 : h.Names.IndexOf(above), commit.GetProperty("file").GetString()!, name);
        }
        return h;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("rejected", "Not made yet");
        t.Legend("visited", "Ancestor of the new base");
        t.Legend("frontier", "On the branch only");
        t.Legend("pivot", "Merge base");
        t.Legend("active", "Being replayed");
        t.Legend("done", "New commit, and the lines it changed");
        t.Legend("path", "Replayed: the old commit is left behind");
        t.Legend("tree", "Dropped: already in the new base");
        t.Legend("target", "Conflict");
        bool merging = input.GetProperty("mode").GetString() == "merge";
        History h = Read(input);
        int originals = h.Names.Count;
        int branch = h.Names.IndexOf(input.GetProperty("branch").GetString()!);
        int onto = h.Names.IndexOf(input.GetProperty("onto").GetString()!);
        // A first run, not shown, finds out which commits will be made, so that the picture has a place for each.
        History plan = Read(input);
        Tracer quiet = Tracer.None();
        TracedText quietBefore = quiet.Text("parent", "");
        TracedText quietAfter = quiet.Text("commit", "");
        TracedText quietTip = quiet.Text("tip", plan.Files[onto]);
        if (merging)
        {
            Merge(plan, branch, onto, quietBefore, quietAfter, quietTip, quiet);
        }
        else
        {
            RebaseOnto(plan, branch, onto, quietBefore, quietAfter, quietTip, quiet);
        }
        h.Picture = t.Graph("history", Drawing(plan, onto, originals));
        for (int k = originals; k < plan.Names.Count; k++)
        {
            h.Mark(k, "rejected");
        }
        TracedText before = t.Text("parent", "");
        TracedText after = t.Text("commit", "");
        TracedText tip = t.Text("new tip", h.Files[onto]);
        int made;
        if (merging)
        {
            made = Merge(h, branch, onto, before, after, tip, t);
            if (made < 0)
            {
                t.Note("The merge stops with a conflict left to resolve by hand");
            }
            else if (made >= originals)
            {
                t.Note($"One new commit, m, has two parents, {h.Names[onto]} and {h.Names[branch]}. Nothing was "
                    + "rewritten: every old commit is still in the history, and the history is no longer a line");
            }
            return;
        }
        made = RebaseOnto(h, branch, onto, before, after, tip, t);
        int replayed = h.Names.Count - originals;
        if (made < 0)
        {
            t.Note($"The replay stops after {replayed} new commit{(replayed != 1 ? "s" : "")}. Someone has to "
                + $"resolve the conflict and continue, or give up and go back to {h.Names[branch]}");
        }
        else if (made >= originals)
        {
            t.Note($"The branch now ends at {h.Names[made]}, in one line after {h.Names[onto]}, as if the work had "
                + "started there. The commits are new ones; the old ones are left behind with no branch on them");
        }
        else if (made == onto)
        {
            t.Note($"Every change of the branch is already in {h.Names[onto]}: the branch now ends there");
        }
    }
}

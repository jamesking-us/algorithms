// Syntax-tree diff: compare two versions of a program as trees, not as lines. First match what did
// not change: going down from the root of the old tree, a subtree that occurs unchanged in the new tree is
// matched whole, found by its hash. Then, going up from the leaves, match each remaining node with the
// node of the same kind that shares the largest part of its children. What the matching leaves over is
// the edit script: an unmatched node is an insert or a delete, a matched node with another name is an
// update, and a matched node in another place is a move.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class SyntaxTreeDiff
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

    /// <summary>A syntax tree. Each node has a kind (a call, a name, an assignment), a name that may be
    /// empty, and children in order. The hash of a node covers its whole subtree.</summary>
    public sealed class Tree
    {
        public List<int> Parent { get; } = []; // every parent comes before its children
        public List<string> Kind { get; } = [];
        public List<string> Name { get; } = [];
        public List<List<int>> Children { get; } = [];
        public uint[] Hash { get; }

        public Tree(JsonElement spec)
        {
            foreach (JsonElement node in spec.EnumerateArray())
            {
                Parent.Add(node[0].GetInt32());
                Kind.Add(node[1].GetString()!);
                Name.Add(node[2].GetString()!);
                Children.Add([]);
            }
            for (int k = 1; k < Size; k++)
            {
                Children[Parent[k]].Add(k);
            }
            Hash = new uint[Size];
            for (int k = Size - 1; k >= 0; k--)
            {
                string text = Kind[k] + ":" + Name[k];
                foreach (int child in Children[k])
                {
                    text += "," + Hash[child];
                }
                Hash[k] = Fnv1a(text);
            }
        }

        public int Size => Parent.Count;

        public string Label(int k) => Name[k] != "" ? Name[k] : Kind[k];
    }

    public static List<TracedNode> Draw(Tree tree, TracedNodes nodes)
    {
        List<TracedNode> picture = [];
        for (int k = 0; k < tree.Size; k++)
        {
            picture.Add(nodes.Create(k, tree.Label(k)));
        }
        for (int k = 0; k < tree.Size; k++)
        {
            if (tree.Children[k].Count > 0)
            {
                picture[k].SetChildren(tree.Children[k].Select(child => picture[child]));
            }
        }
        return picture;
    }

    public sealed class Diff(Tree old, Tree fresh, List<TracedNode> oldPicture, List<TracedNode> newPicture,
        TracedGrid script)
    {
        private readonly int[] _toNew = Enumerable.Repeat(-1, old.Size).ToArray(); // the new node each old node is matched with, or -1
        private readonly int[] _toOld = Enumerable.Repeat(-1, fresh.Size).ToArray();

        /// <summary>The edit script: what is done, to which old node (or -1) and which new node (or
        /// -1).</summary>
        public List<(string What, int A, int B)> Edits { get; } = [];

        private void Pair(int a, int b, string state)
        {
            _toNew[a] = b;
            _toOld[b] = a;
            oldPicture[a].Mark(state);
            newPicture[b].Mark(state);
        }

        /// <summary>Two identical subtrees: every node is matched with the node in the same
        /// place.</summary>
        private void PairSubtrees(int a, int b)
        {
            Pair(a, b, "done");
            for (int i = 0; i < old.Children[a].Count; i++)
            {
                PairSubtrees(old.Children[a][i], fresh.Children[b][i]);
            }
        }

        /// <summary>Is nothing in the subtree of new node b matched yet?</summary>
        private bool Untouched(int b) => _toOld[b] < 0 && fresh.Children[b].All(Untouched);

        /// <summary>Match the subtree of old node a whole if the new tree holds the same subtree, and
        /// look inside it if not. A single leaf says too little to be matched this way, unless it is the
        /// root.</summary>
        private void TopDown(int a)
        {
            if (old.Children[a].Count > 0 || old.Parent[a] < 0)
            {
                for (int b = 0; b < fresh.Size; b++)
                {
                    if (fresh.Hash[b] == old.Hash[a] && Untouched(b))
                    {
                        PairSubtrees(a, b);
                        return;
                    }
                }
            }
            foreach (int child in old.Children[a])
            {
                TopDown(child);
            }
        }

        /// <summary>How many children of old node a have a counterpart among the children of new node b:
        /// the child they are matched with, or an identical leaf that is still free.</summary>
        private int Common(int a, int b)
        {
            var taken = new bool[fresh.Children[b].Count];
            int count = 0;
            foreach (int child in old.Children[a])
            {
                if (_toNew[child] >= 0)
                {
                    if (fresh.Parent[_toNew[child]] == b)
                    {
                        count++;
                    }
                    continue;
                }
                for (int j = 0; j < fresh.Children[b].Count; j++)
                {
                    int other = fresh.Children[b][j];
                    if (!taken[j] && _toOld[other] < 0 && fresh.Hash[other] == old.Hash[child])
                    {
                        taken[j] = true;
                        count++;
                        break;
                    }
                }
            }
            return count;
        }

        /// <summary>Nodes a and b are matched. Pair off their children that are still free: first the
        /// identical ones, then those of the same kind, in order, and so on down. A pair that is not
        /// identical will show up as an update.</summary>
        private void Adopt(int a, int b)
        {
            foreach (bool exact in new[] { true, false })
            {
                foreach (int child in old.Children[a])
                {
                    if (_toNew[child] >= 0)
                    {
                        continue;
                    }
                    foreach (int other in fresh.Children[b])
                    {
                        if (_toOld[other] >= 0 || fresh.Kind[other] != old.Kind[child])
                        {
                            continue;
                        }
                        if (exact && fresh.Hash[other] != old.Hash[child])
                        {
                            continue;
                        }
                        Pair(child, other, "visited");
                        Adopt(child, other);
                        break;
                    }
                }
            }
        }

        /// <summary>After its children, match old node a with the free new node of the same kind that
        /// shares the largest part of its children, if that is at least half.</summary>
        private void BottomUp(int a)
        {
            foreach (int child in old.Children[a])
            {
                BottomUp(child);
            }
            if (_toNew[a] >= 0 || old.Children[a].Count == 0)
            {
                return;
            }
            int mine = old.Children[a].Count;
            int best = -1;
            int bestCommon = 0;
            for (int b = 0; b < fresh.Size; b++)
            {
                if (_toOld[b] >= 0 || fresh.Kind[b] != old.Kind[a])
                {
                    continue;
                }
                int shared = Common(a, b);
                int theirs = fresh.Children[b].Count;
                // the share is 2 * shared / (mine + theirs); compare two shares without dividing
                if (4 * shared >= mine + theirs
                    && (best < 0 || shared * (mine + fresh.Children[best].Count) > bestCommon * (mine + theirs)))
                {
                    best = b;
                    bestCommon = shared;
                }
            }
            if (best >= 0)
            {
                Pair(a, best, "visited");
                Adopt(a, best);
            }
        }

        /// <summary>Which children of new node b can stay where they are: of those that were children of
        /// old node a, a longest run that is still in its old order. The others have to be moved.</summary>
        private bool[] Stay(int a, int b)
        {
            List<int> kids = fresh.Children[b];
            var was = new int[kids.Count]; // the place each child had among the children of a, or -1
            for (int j = 0; j < kids.Count; j++)
            {
                int partner = _toOld[kids[j]];
                was[j] = a >= 0 && partner >= 0 && old.Parent[partner] == a ? old.Children[a].IndexOf(partner) : -1;
            }
            var longest = new int[kids.Count]; // the longest rising run that ends at child j
            var before = new int[kids.Count];
            Array.Fill(before, -1);
            int end = -1;
            for (int j = 0; j < kids.Count; j++)
            {
                if (was[j] < 0)
                {
                    continue;
                }
                longest[j] = 1;
                for (int i = 0; i < j; i++)
                {
                    if (was[i] >= 0 && was[i] < was[j] && longest[i] + 1 > longest[j])
                    {
                        longest[j] = longest[i] + 1;
                        before[j] = i;
                    }
                }
                if (end < 0 || longest[j] > longest[end])
                {
                    end = j;
                }
            }
            var keep = new bool[kids.Count];
            while (end >= 0)
            {
                keep[end] = true;
                end = before[end];
            }
            return keep;
        }

        private void Edit(string what, int a, int b, string text, string state)
        {
            Edits.Add((what, a, b));
            if (a >= 0)
            {
                oldPicture[a].Mark(state);
            }
            if (b >= 0)
            {
                newPicture[b].Mark(state);
            }
            int row = script.AddRow(text);
            script.Set(row, 0, Edits.Count);
        }

        /// <summary>Write the edits that produce new node b and everything below it.</summary>
        private void Describe(int b, bool stays)
        {
            int a = _toOld[b];
            if (a < 0)
            {
                Edit("insert", -1, b, "insert " + fresh.Label(b), "target");
            }
            else
            {
                if (old.Name[a] != fresh.Name[b])
                {
                    Edit("update", a, b, "update " + old.Label(a) + " to " + fresh.Label(b), "path");
                }
                if (!stays)
                {
                    Edit("move", a, b, "move " + fresh.Label(b), "frontier");
                }
            }
            bool[] keep = Stay(a, b);
            for (int j = 0; j < fresh.Children[b].Count; j++)
            {
                Describe(fresh.Children[b][j], keep[j]);
            }
        }

        /// <summary>Delete what is left of the old tree: the nodes nothing was matched with, children
        /// first.</summary>
        private void Remove(int a)
        {
            foreach (int child in old.Children[a])
            {
                Remove(child);
            }
            if (_toNew[a] < 0)
            {
                Edit("delete", a, -1, "delete " + old.Label(a), "target");
            }
        }

        public List<(string What, int A, int B)> Run()
        {
            TopDown(0);
            BottomUp(0);
            Describe(0, _toOld[0] == 0);
            Remove(0);
            return Edits;
        }
    }

    /// <summary>The length of a longest common subsequence of two lists of lines: what a line diff
    /// keeps.</summary>
    public static int CommonLines(IReadOnlyList<string> a, IReadOnlyList<string> b)
    {
        var longest = new int[a.Count + 1, b.Count + 1];
        for (int i = a.Count - 1; i >= 0; i--)
        {
            for (int j = b.Count - 1; j >= 0; j--)
            {
                if (a[i] == b[j])
                {
                    longest[i, j] = longest[i + 1, j + 1] + 1;
                }
                else
                {
                    longest[i, j] = Math.Max(longest[i + 1, j], longest[i, j + 1]);
                }
            }
        }
        return longest[0, 0];
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Matched: an identical subtree");
        t.Legend("visited", "Matched: same kind, enough children in common");
        t.Legend("path", "Update: same node, new name");
        t.Legend("frontier", "Move: same node, new place");
        t.Legend("target", "Inserted or deleted");
        var old = new Tree(input.GetProperty("old"));
        var fresh = new Tree(input.GetProperty("new"));
        List<TracedNode> oldPicture = Draw(old, t.Nodes("old tree", "tree"));
        List<TracedNode> newPicture = Draw(fresh, t.Nodes("new tree", "tree"));
        TracedGrid script = t.Table("edit script", [], ["step"]);
        List<(string What, int A, int B)> edits = new Diff(old, fresh, oldPicture, newPicture, script).Run();
        List<string> oldLines = input.GetProperty("old_lines").EnumerateArray().Select(line => line.GetString()!).ToList();
        List<string> newLines = input.GetProperty("new_lines").EnumerateArray().Select(line => line.GetString()!).ToList();
        int kept = CommonLines(oldLines, newLines);
        int removed = oldLines.Count - kept;
        int added = newLines.Count - kept;
        t.Set("tree diff: edits", edits.Count);
        t.Set("line diff: lines removed", removed);
        t.Set("line diff: lines added", added);
        if (edits.Count == 0)
        {
            t.Note("The trees are the same: nothing to do");
        }
        else if (edits.All(edit => edit.What is "insert" or "delete") && edits.Count == old.Size + fresh.Size)
        {
            t.Note($"Nothing could be matched: the tree diff deletes all {old.Size} old nodes and inserts all "
                + $"{fresh.Size} new ones, and says no more than the line diff does");
        }
        else
        {
            t.Note($"The tree diff is {edits.Count} edit{(edits.Count != 1 ? "s" : "")}. A line diff of the same "
                + $"change removes {removed} line{(removed != 1 ? "s" : "")} and adds {added}");
        }
    }
}

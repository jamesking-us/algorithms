// Merkle tree sync: two machines each hold a copy of the same set of files and want to find the files
// that differ without sending them all. Each side summarises its copy as a tree of hashes: a leaf is the
// hash of one file, and every node above is the hash of its two children. Compare the roots; where two
// hashes are equal everything below is equal and is skipped, and where they differ the comparison moves
// down to the children, until it reaches the files that differ.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class MerkleTreeSync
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

    /// <summary>Fold a 32-bit hash to 16 bits by xoring its two halves, so that four hex digits show
    /// it.</summary>
    public static int Fold16(uint h) => (int)((h >> 16) ^ (h % 65536));

    /// <summary>A 16-bit hash as four hexadecimal digits.</summary>
    public static string Hex4(int h)
    {
        const string digits = "0123456789abcdef";
        string result = "";
        for (int shift = 12; shift >= 0; shift -= 4)
        {
            result += digits[(h >> shift) % 16];
        }
        return result;
    }

    /// <summary>A hash tree over the slots of a fixed list of file names. The shape depends only on the
    /// number of names, so two machines that agree on the names build trees whose nodes correspond one to
    /// one. Nodes are numbered in the order they are finished: children before their parent, the root
    /// last.</summary>
    public sealed class HashTree
    {
        public List<int> Hash { get; } = [];
        public List<int> Left { get; } = []; // the children of each node, or -1 for a leaf
        public List<int> Right { get; } = [];
        public List<int> File { get; } = []; // the first file under each node: for a leaf, its own
        public int Root { get; }

        public HashTree(IReadOnlyList<string> names, IReadOnlyList<string> contents)
        {
            Root = Build(names, contents, 0, names.Count);
        }

        /// <summary>Build the subtree over `count` files starting at file `first`. Return its top
        /// node.</summary>
        private int Build(IReadOnlyList<string> names, IReadOnlyList<string> contents, int first, int count)
        {
            if (count == 1)
            {
                // A leaf hashes the name with the content; a file that is absent has empty content.
                return Add(Fold16(Fnv1a(names[first] + "=" + contents[first])), -1, -1, first);
            }
            int half = (count + 1) / 2;
            int left = Build(names, contents, first, half);
            int right = Build(names, contents, first + half, count - half);
            return Add(Fold16(Fnv1a(Hex4(Hash[left]) + Hex4(Hash[right]))), left, right, first);
        }

        private int Add(int h, int left, int right, int file)
        {
            Hash.Add(h);
            Left.Add(left);
            Right.Add(right);
            File.Add(file);
            return Hash.Count - 1;
        }
    }

    /// <summary>Draw a tree: one traced node per tree node, showing its hash, with the file name under a
    /// leaf.</summary>
    public static List<TracedNode> Draw(HashTree tree, IReadOnlyList<string> names, TracedNodes nodes)
    {
        var picture = new List<TracedNode>();
        for (int k = 0; k < tree.Hash.Count; k++)
        {
            TracedNode node = nodes.Create(tree.Hash[k], Hex4(tree.Hash[k]));
            if (tree.Left[k] < 0)
            {
                node.Note(names[tree.File[k]]);
            }
            else
            {
                node.SetLeft(picture[tree.Left[k]]);
                node.SetRight(picture[tree.Right[k]]);
            }
            picture.Add(node);
        }
        return picture;
    }

    public sealed class Sync(HashTree ours, HashTree theirs, List<TracedNode> picture, Tracer t)
    {
        public int Compared { get; private set; } // how many hashes have been asked for and compared
        public List<int> Differing { get; } = []; // the files found to differ

        /// <summary>Compare one node of our tree with the same node of theirs, and go down only if they
        /// differ.</summary>
        public void Compare(int node)
        {
            int mine = picture[node].Value();
            int yours = theirs.Hash[node]; // in a real sync this is one request to the other machine
            Compared++;
            t.Set("their hash", Hex4(yours));
            t.Set("hashes compared", Compared);
            if (mine == yours)
            {
                picture[node].Mark("done"); // everything below is the same: skip it
            }
            else if (ours.Left[node] < 0)
            {
                picture[node].Mark("target");
                Differing.Add(ours.File[node]);
            }
            else
            {
                picture[node].Mark("path");
                Compare(ours.Left[node]);
                Compare(ours.Right[node]);
            }
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Same hash: skip everything below");
        t.Legend("path", "Hashes differ: look below");
        t.Legend("target", "This file differs");
        List<string> names = input.GetProperty("names").EnumerateArray().Select(n => n.GetString()!).ToList();
        List<string> ourFiles = input.GetProperty("ours").EnumerateArray().Select(c => c.GetString()!).ToList();
        List<string> theirFiles = input.GetProperty("theirs").EnumerateArray().Select(c => c.GetString()!).ToList();
        var ours = new HashTree(names, ourFiles);
        var theirs = new HashTree(names, theirFiles);
        List<TracedNode> picture = Draw(ours, names, t.Nodes("our tree", "tree"));
        var sync = new Sync(ours, theirs, picture, t);
        sync.Compare(ours.Root);
        int files = names.Count;
        if (sync.Differing.Count == 0)
        {
            t.Note($"The roots are equal, so all {files} files are: one comparison instead of {files}");
            return;
        }
        foreach (int file in sync.Differing)
        {
            if (ourFiles[file] == "")
            {
                t.Note($"File {names[file]} exists only on their side: fetch it");
            }
            else if (theirFiles[file] == "")
            {
                t.Note($"File {names[file]} exists only on our side: send it");
            }
        }
        string found = string.Join(", ", sync.Differing.Select(file => names[file]));
        t.Note($"{sync.Compared} hashes compared to find {sync.Differing.Count} of {files} files that differ ({found}). "
            + $"Comparing the hash of every file takes {files}");
    }
}

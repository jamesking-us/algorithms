// A Merkle tree: a tree of hashes over a list of data blocks, whose root stands for all of them.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// A hash tree over a fixed list of blocks. Every leaf holds the hash of a block, every other node the hash of its two children.
///
/// A node over n > 1 blocks puts the largest power of two below n on its left and the rest
/// on its right. A block left over at the end of a level is therefore not paired with a
/// copy of itself: it moves up unchanged until it has a partner.
/// </summary>
public sealed class MerkleTree
{
    private const long Offset = 2166136261;  // where the 32-bit FNV-1a hash starts
    private const long Prime = 16777619;  // what it multiplies by after every byte
    private const long Leaf = 0;  // the first byte hashed for a block
    private const long Inner = 1;  // the first byte hashed for a pair of hashes
    private const string Hex = "0123456789abcdef";

    private readonly Tracer _t;
    private readonly TracedNodes _nodes;
    private readonly List<TracedNode> _leaves = [];  // the leaf of each block, by block number
    private readonly List<TracedNode?> _parents = [];  // by node id
    private readonly List<int> _sizes = [];  // how many blocks lie under each node, by node id
    private readonly List<TracedNode> _marked = [];  // nodes still marked by the last operation
    private int _compared;  // how many pairs of nodes the last comparison of two trees looked at
    private readonly TracedNode _root;

    public MerkleTree(Tracer t, string id, List<string> blocks)
    {
        _t = t;
        _nodes = t.Nodes(id, "tree");
        _root = Build(blocks, 0, blocks.Count);
        _nodes.Pointer("root", _root);
    }

    public TracedNode Root => _root;

    /// <summary>One step of FNV-1a: fold one byte into a 32-bit state. The product stays below 2^57.</summary>
    private static long Mix(long state, long value) => ((state ^ value) * Prime) & 0xFFFFFFFF;

    /// <summary>Fold a 32-bit state into the 16 bits that this tree stores and shows.</summary>
    private static int Fold(long state) => (int)((state >> 16) ^ (state & 0xFFFF));

    /// <summary>The hash of a data block: a string of ASCII characters.</summary>
    public static int HashBlock(string block)
    {
        long state = Mix(Offset, Leaf);
        foreach (char letter in block)
        {
            state = Mix(state, letter);
        }
        return Fold(state);
    }

    /// <summary>The hash of two hashes, in this order.</summary>
    public static int HashPair(int left, int right)
    {
        long state = Mix(Offset, Inner);
        state = Mix(state, left >> 8);
        state = Mix(state, left & 0xFF);
        state = Mix(state, right >> 8);
        state = Mix(state, right & 0xFF);
        return Fold(state);
    }

    /// <summary>A 16-bit hash as four hexadecimal digits.</summary>
    public static string Hex4(int value)
    {
        return new string(new char[] { Hex[(value >> 12) & 15], Hex[(value >> 8) & 15], Hex[(value >> 4) & 15], Hex[value & 15] });
    }

    /// <summary>Build the subtree over `count` blocks starting at block `first`. Returns its top node.</summary>
    private TracedNode Build(List<string> blocks, int first, int count)
    {
        if (count == 1)
        {
            TracedNode leaf = Create(HashBlock(blocks[first]), 1);
            leaf.Note(blocks[first]);
            _leaves.Add(leaf);
            return leaf;
        }
        int half = 1;
        while (half * 2 < count)
        {
            half *= 2;
        }
        TracedNode left = Build(blocks, first, half);
        TracedNode right = Build(blocks, first + half, count - half);
        if (count - half < half)
        {
            _t.Note($"The left side takes {half} of these {count} blocks and the right side the other {count - half}: " +
                    "the shorter subtree is paired as it is, not padded with copies");
        }
        int leftHash = left.Value();
        int rightHash = right.Value();
        TracedNode top = Create(HashPair(leftHash, rightHash), count);
        top.SetRight(right);
        top.SetLeft(left);
        _parents[left.Id] = top;
        _parents[right.Id] = top;
        return top;
    }

    /// <summary>
    /// The inclusion proof for block `index`: the sibling at every level from its leaf up to the root.
    ///
    /// Each step also says whether the sibling is on the left. The proof holds one hash for
    /// each level, however many blocks there are.
    /// </summary>
    public List<(TracedNode Sibling, bool OnLeft)> Prove(int index)
    {
        ClearMarks();
        _t.Note($"Prove that block {index} is in the tree: collect the sibling of every node on the way up");
        var proof = new List<(TracedNode Sibling, bool OnLeft)>();
        string shown = "";
        TracedNode node = _leaves[index];
        Mark(node, "target");
        while (node != _root)
        {
            TracedNode above = _parents[node.Id]!;
            bool onLeft = above.Right == node;
            TracedNode sibling = (onLeft ? above.Left : above.Right)!;
            Mark(sibling, "frontier");
            proof.Add((sibling, onLeft));
            shown += (shown == "" ? "" : ", ") + (onLeft ? "left " : "right ") + Hex4(sibling.Peek());
            _t.Set("proof", shown);
            node = above;
            Mark(node, "path");
        }
        return proof;
    }

    /// <summary>
    /// Does `block` with this proof lead to the root?
    ///
    /// The answer comes from the block, the proof hashes and the root hash only. `index` is
    /// used just to show the verdict on the leaf that the proof was made for.
    /// </summary>
    public bool Verify(int index, string block, List<(TracedNode Sibling, bool OnLeft)> proof)
    {
        _t.Note($"Verify \"{block}\": hash it, then combine with each proof hash in turn");
        int current = HashBlock(block);
        _t.Set("hash", Hex4(current));
        foreach ((TracedNode sibling, bool onLeft) in proof)
        {
            int other = sibling.Value();
            current = onLeft ? HashPair(other, current) : HashPair(current, other);
            _t.Set("hash", Hex4(current));
        }
        int expected = _root.Value();
        bool accepted = current == expected;
        if (accepted)
        {
            _t.Note($"{Hex4(current)} is the root: \"{block}\" is the block that was hashed into the tree");
            Mark(_leaves[index], "done");
        }
        else
        {
            _t.Note($"{Hex4(current)} is not the root {Hex4(expected)}: \"{block}\" is not what was hashed into the tree");
            Mark(_leaves[index], "rejected");
        }
        return accepted;
    }

    /// <summary>The numbers of the blocks in which a tree over equally many blocks differs from this one.</summary>
    public List<int> Differences(MerkleTree other)
    {
        ClearMarks();
        _t.Note("Compare the two trees from the roots down: equal hashes mean equal blocks below");
        var found = new List<int>();
        _compared = 0;
        Compare(_root, other._root, 0, found);
        return found;
    }

    /// <summary>Compare two nodes in the same place in the two trees, over the blocks from `first` on.</summary>
    private void Compare(TracedNode mine, TracedNode theirs, int first, List<int> found)
    {
        int myHash = mine.Value();
        int theirHash = theirs.Value();
        _compared++;
        _t.Set("compared", _compared);
        if (myHash == theirHash)
        {
            // Everything below is the same: there is nothing to look for here.
            Mark(mine, "rejected");
            theirs.Mark("rejected");
            return;
        }
        TracedNode? left = mine.Left;
        if (left is null)
        {
            Mark(mine, "target");
            theirs.Mark("target");
            found.Add(first);
            _t.Note($"Block {first} differs");
            return;
        }
        Mark(mine, "path");
        theirs.Mark("path");
        Compare(left, theirs.Left!, first, found);
        Compare(mine.Right!, theirs.Right!, first + _sizes[left.Id], found);
    }

    /// <summary>A new node that holds a hash and stands over `size` blocks.</summary>
    private TracedNode Create(int value, int size)
    {
        _parents.Add(null);
        _sizes.Add(size);
        return _nodes.Create(value, Hex4(value));
    }

    /// <summary>Mark a node until the next operation clears it.</summary>
    private void Mark(TracedNode node, string state)
    {
        node.Mark(state);
        if (!_marked.Contains(node))
        {
            _marked.Add(node);
        }
    }

    /// <summary>Remove the marks the last operation left.</summary>
    private void ClearMarks()
    {
        foreach (TracedNode node in _marked)
        {
            node.Mark("idle");
        }
        _marked.Clear();
    }

    private static List<string> Strings(JsonElement list)
    {
        var values = new List<string>();
        foreach (JsonElement item in list.EnumerateArray())
        {
            values.Add(item.GetString()!);
        }
        return values;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        List<string> blocks = Strings(input.GetProperty("blocks"));
        var tree = new MerkleTree(t, "tree", blocks);
        t.Set("root", Hex4(tree.Root.Peek()));
        int proved = 0;  // the block that the last proof was made for
        var proof = new List<(TracedNode Sibling, bool OnLeft)>();
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string name = operation[0].GetString()!;
            if (name == "prove")
            {
                proved = operation[1].GetInt32();
                proof = tree.Prove(proved);
            }
            else if (name == "verify")
            {
                tree.Verify(proved, operation[1].GetString()!, proof);
            }
        }
        // A second tree over as many blocks, to be compared with the first.
        List<string> copy = Strings(input.GetProperty("copy"));
        if (copy.Count == blocks.Count)
        {
            var other = new MerkleTree(t, "copy", copy);
            tree.Differences(other);
        }
    }
}

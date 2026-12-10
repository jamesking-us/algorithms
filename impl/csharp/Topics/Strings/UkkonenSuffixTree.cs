// Ukkonen's algorithm: build the suffix tree of a text online, one character at a time, in O(n).
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

public static class UkkonenSuffixTree
{
    public const int Root = 0;

    /// <summary>
    /// A compressed trie of every suffix of the text. Each link carries a piece of the text, kept
    /// as two positions: start, and stop for an internal node or the global end for a leaf.
    /// The active point (node, edge, length) is where the next suffix to be added ends: length
    /// characters down the link out of node that begins with the character at position edge.
    /// Remainder counts the suffixes still waiting to be added.
    /// </summary>
    public sealed class SuffixTree
    {
        private readonly TracedText _text;
        private readonly string _s;
        private readonly Tracer _t;
        public readonly TracedNodes Tree;
        private readonly List<int> _start = [];
        private readonly List<int> _stop = []; // the last position of an internal node's link; unused for a leaf
        private readonly List<bool> _isLeaf = [];
        private readonly List<int> _link = []; // the suffix link of an internal node
        private readonly List<int> _parent = [];
        private readonly List<Dictionary<char, int>> _children = []; // by first character of the link
        private readonly List<string> _drawn = []; // the label the link from the parent is drawn with
        public readonly List<TracedNode> Visual = [];
        private readonly List<string> _names = [];
        public readonly List<int> Leaves = []; // in the order made
        private int _end = -1; // the global end: every leaf's link runs to here
        private int _internal; // internal nodes made so far, named A, B, C...
        private int _activeNode = Root;
        private int _activeEdge;
        private int _activeLength;
        private int _remainder;
        public int Remainder => _remainder;

        public SuffixTree(TracedText text, Tracer t)
        {
            _text = text;
            _s = text.ToString();
            _t = t;
            Tree = t.Nodes("suffix tree", "tree");
            NewNode(-1, -1, false, "R");
        }

        private int NewNode(int start, int stop, bool leaf, string name)
        {
            int v = _start.Count;
            _start.Add(start);
            _stop.Add(stop);
            _isLeaf.Add(leaf);
            _link.Add(Root);
            _parent.Add(-1);
            _children.Add([]);
            _drawn.Add("");
            _names.Add(name);
            Visual.Add(Tree.Create(v, name));
            return v;
        }

        private int Last(int v) => _isLeaf[v] ? _end : _stop[v];

        private int EdgeLength(int v) => Last(v) - _start[v] + 1;

        /// <summary>Make v the child of above on the link that begins with v's first character, and draw that link.</summary>
        private void Hang(int above, int v)
        {
            string label = _s.Substring(_start[v], EdgeLength(v));
            _children[above][label[0]] = v;
            Visual[above].SetChild(label, Visual[v]);
            if (_parent[v] == above && _drawn[v] != "" && _drawn[v] != label)
            {
                Visual[above].SetChild(_drawn[v], null); // the old drawing of the same link
            }
            _parent[v] = above;
            _drawn[v] = label;
        }

        private void SetLink(int v, int target)
        {
            _link[v] = target;
            Visual[v].Note("→" + _names[target]);
        }

        public void ShowActive()
        {
            string edge = _activeLength > 0 ? _s[_activeEdge].ToString() : "-";
            Tree.Pointer("active", Visual[_activeNode]);
            _t.Set("active point", $"({_names[_activeNode]}, {edge}, {_activeLength})");
        }

        private void ShowRemainder(int i)
        {
            _t.Set("remainder", _remainder);
            _text.Range("remainder", i - _remainder + 1, i);
        }

        /// <summary>Phase i: add every suffix that ends with the character at position i.</summary>
        public void Extend(int i)
        {
            _end = i; // rule 1: every leaf grows by one character, and no leaf is visited
            RedrawLeaves();
            _remainder++;
            ShowRemainder(i);
            int lastNew = -1; // the internal node made last in this phase, waiting for its suffix link
            while (_remainder > 0)
            {
                if (_activeLength == 0) _activeEdge = i;
                char c = _text.Get(_activeEdge);
                if (!_children[_activeNode].TryGetValue(c, out int next))
                {
                    // Rule 2: nothing leaves the active node with this character. Hang a new leaf there.
                    NewLeaf(_activeNode, i);
                    if (lastNew >= 0)
                    {
                        SetLink(lastNew, _activeNode);
                        lastNew = -1;
                    }
                }
                else
                {
                    int length = EdgeLength(next);
                    if (_activeLength >= length)
                    {
                        // The active point lies beyond this link: walk down to the node at its end and try again.
                        _activeEdge += length;
                        _activeLength -= length;
                        _activeNode = next;
                        ShowActive();
                        continue;
                    }
                    if (_text.Equal(_start[next] + _activeLength, _text, i))
                    {
                        // Rule 3: the suffix is already in the tree. So are all shorter ones: the phase ends.
                        if (lastNew >= 0)
                        {
                            SetLink(lastNew, _activeNode);
                            lastNew = -1;
                        }
                        _activeLength++;
                        ShowActive();
                        _t.Note($"'{_s[i]}' already follows the active point: rule 3, the phase ends " +
                                $"with {_remainder} suffix{(_remainder > 1 ? "es" : "")} still to add");
                        break;
                    }
                    // Rule 2 inside a link: split it at the active point and hang a new leaf from the new node.
                    int middle = Split(next);
                    NewLeaf(middle, i);
                    if (lastNew >= 0) SetLink(lastNew, middle);
                    lastNew = middle;
                }
                _remainder--;
                ShowRemainder(i);
                if (_activeNode == Root && _activeLength > 0)
                {
                    _activeLength--; // the next suffix is one character shorter: drop its first character
                    _activeEdge = i - _remainder + 1;
                }
                else if (_activeNode != Root)
                {
                    _activeNode = _link[_activeNode]; // the same place for the next shorter suffix
                }
                ShowActive();
            }
        }

        private int NewLeaf(int above, int i)
        {
            int leaf = NewNode(i, -1, true, (i - _remainder + 1).ToString()); // named by the suffix it ends
            Leaves.Add(leaf);
            Hang(above, leaf);
            return leaf;
        }

        /// <summary>Put a new internal node on the link to next, active length characters down.</summary>
        private int Split(int next)
        {
            int above = _activeNode;
            string old = _drawn[next];
            _t.Note($"Split the link \"{old}\" after \"{old[.._activeLength]}\"");
            int middle = NewNode(_start[next], _start[next] + _activeLength - 1, false, ((char)('A' + _internal)).ToString());
            _internal++;
            Hang(above, middle);
            _start[next] += _activeLength;
            Hang(middle, next);
            Visual[above].SetChild(old, null);
            return middle;
        }

        /// <summary>Only the drawing: each leaf's link ends at the global end, so in memory nothing changes.</summary>
        private void RedrawLeaves()
        {
            foreach (int leaf in Leaves) Hang(_parent[leaf], leaf);
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Leaf");
        TracedText text = t.Text("text", input.GetProperty("text").GetString()!);
        var tree = new SuffixTree(text, t);
        tree.Tree.Pointer("root", tree.Visual[Root]);
        tree.ShowActive();
        for (int i = 0; i < text.Length; i++)
        {
            text.Pointer("i", i);
            t.Set("end", i);
            tree.Extend(i);
        }
        text.Pointer("i", -1);
        if (tree.Remainder > 0) // only when the text does not end with a unique character
        {
            text.Range("remainder", 0, -1);
        }
        foreach (int leaf in tree.Leaves) tree.Visual[leaf].Mark("done");
        t.Note($"{tree.Leaves.Count} leaves, one for each suffix, and the $ keeps every suffix from ending inside another");
    }
}

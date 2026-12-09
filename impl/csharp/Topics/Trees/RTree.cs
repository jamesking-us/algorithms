// An R-tree: rectangles grouped into nodes of bounded size, each node holding the bounding box of its group, so that a search visits only nodes whose box meets the query.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// Guttman's R-tree with the quadratic split.
/// A node holds at most `capacity` entries and, unless it is the root, at least
/// `capacity / 2`. A new rectangle goes down to the leaf whose box grows least to take it.
/// A node that overflows is split in two, and the split may climb to the root, which is how
/// the tree grows taller: from the top, so that every leaf stays at the same depth.
/// </summary>
public sealed class RTree
{
    /// <summary>A rectangle: x_lo, y_lo, x_hi, y_hi.</summary>
    public readonly record struct Rect(int XLo, int YLo, int XHi, int YHi)
    {
        public int Area => (XHi - XLo) * (YHi - YLo);

        public Rect Union(Rect b) =>
            new(Math.Min(XLo, b.XLo), Math.Min(YLo, b.YLo), Math.Max(XHi, b.XHi), Math.Max(YHi, b.YHi));

        /// <summary>How much this box's area grows if it has to cover r as well.</summary>
        public int Enlargement(Rect r) => Union(r).Area - Area;

        /// <summary>Whether two rectangles share a point; touching edges count.</summary>
        public bool Overlaps(Rect b) => XLo <= b.XHi && b.XLo <= XHi && YLo <= b.YHi && b.YLo <= YHi;

        public List<(double X, double Y)> Corners() => [(XLo, YLo), (XHi, YLo), (XHi, YHi), (XLo, YHi)];
    }

    /// <summary>A node of the R-tree: up to `capacity` entries, rectangles in a leaf and nodes above.</summary>
    private sealed class Node(int number, bool leaf, TracedNode box)
    {
        public readonly int Number = number;
        public readonly string Name = $"N{number + 1}";
        public readonly bool Leaf = leaf;
        public readonly TracedNode Box = box; // how the node is drawn in the tree
        public List<int> Entries = []; // rectangle numbers in a leaf, node numbers above
        public Node? Parent;
        public Rect Mbr; // the bounding box of the entries
    }

    private readonly Tracer _t;
    private readonly TracedPlane _plane;
    private readonly int _capacity;
    private readonly int _minimum;
    private readonly TracedNodes _tree;
    private readonly List<Rect> _rects = [];
    private readonly List<TracedNode> _items = []; // each rectangle's box in the tree
    private readonly List<int> _points = []; // each rectangle's label in the plane
    private readonly List<Node> _nodes = [];
    private Node _root;
    private readonly List<TracedNode> _marked = []; // boxes the last operation marked
    private List<int> _found = []; // rectangles the last search found
    private readonly List<Node> _skipped = []; // nodes the last search skipped

    public RTree(Tracer t, TracedPlane plane, int capacity)
    {
        _t = t;
        _plane = plane;
        _capacity = capacity;
        _minimum = capacity / 2;
        _tree = t.Nodes("tree", "tree");
        _root = NewNode(true);
        _tree.Pointer("root", _root.Box);
        t.Legend("frontier", "Node box");
    }

    private static string RectName(int i) => $"R{i + 1}";

    private Node NewNode(bool leaf)
    {
        int number = _nodes.Count;
        var node = new Node(number, leaf, _tree.Create(number, $"N{number + 1}"));
        _nodes.Add(node);
        return node;
    }

    private Rect EntryRect(Node node, int entry) => node.Leaf ? _rects[entry] : _nodes[entry].Mbr;

    private TracedNode EntryBox(Node node, int entry) => node.Leaf ? _items[entry] : _nodes[entry].Box;

    private string EntryName(Node node, int entry) => node.Leaf ? RectName(entry) : _nodes[entry].Name;

    // -- insertion -------------------------------------------------------------------

    public void Insert(Rect r)
    {
        ClearMarks();
        int i = _rects.Count;
        _rects.Add(r);
        _plane.Path(RectName(i), r.Corners(), closed: true);
        _points.Add(_plane.Add((r.XLo + r.XHi) / 2.0, (r.YLo + r.YHi) / 2.0, RectName(i)));
        _items.Add(_tree.Create(i, RectName(i)));
        Node leaf = ChooseLeaf(r);
        leaf.Entries.Add(i);
        Show(leaf);
        Node? sibling = leaf.Entries.Count > _capacity ? Split(leaf) : null;
        Adjust(leaf, sibling);
    }

    /// <summary>From the root down, take the child whose box grows least; on a tie the smaller box, then the first.</summary>
    private Node ChooseLeaf(Rect r)
    {
        Node node = _root;
        Mark(node.Box, "active");
        while (!node.Leaf)
        {
            int best = -1;
            int bestGrowth = 0;
            int bestArea = 0;
            var growths = new List<string>();
            foreach (int child in node.Entries)
            {
                Rect mbr = _nodes[child].Mbr;
                int growth = mbr.Enlargement(r);
                growths.Add($"{_nodes[child].Name} +{growth}");
                if (best < 0 || growth < bestGrowth || (growth == bestGrowth && mbr.Area < bestArea))
                {
                    best = child;
                    bestGrowth = growth;
                    bestArea = mbr.Area;
                }
            }
            _t.Note($"Choose a child of {node.Name} by growth in area: {string.Join(", ", growths)}");
            node = _nodes[best];
            Mark(node.Box, "active");
        }
        return node;
    }

    /// <summary>Quadratic split: the two entries that would waste the most space together start two groups.</summary>
    private Node Split(Node node)
    {
        List<int> entries = node.Entries;
        int seedA = -1, seedB = -1;
        int worst = 0;
        for (int a = 0; a < entries.Count; a++)
        {
            for (int b = a + 1; b < entries.Count; b++)
            {
                Rect ra = EntryRect(node, entries[a]);
                Rect rb = EntryRect(node, entries[b]);
                int waste = ra.Union(rb).Area - ra.Area - rb.Area;
                if (seedA < 0 || waste > worst)
                {
                    (seedA, seedB, worst) = (a, b, waste);
                }
            }
        }
        _t.Note($"{node.Name} has {entries.Count} entries, one too many: split it. " +
                $"{EntryName(node, entries[seedA])} and {EntryName(node, entries[seedB])} " +
                $"would waste the most area in one box ({worst}): they start the two groups");
        var groupA = new List<int> { entries[seedA] };
        var groupB = new List<int> { entries[seedB] };
        Rect boxA = EntryRect(node, entries[seedA]);
        Rect boxB = EntryRect(node, entries[seedB]);
        var rest = entries.Where((e, k) => k != seedA && k != seedB).ToList();
        while (rest.Count > 0)
        {
            // A group that needs every remaining entry to reach the minimum takes them all.
            if (groupA.Count + rest.Count == _minimum)
            {
                foreach (int e in rest)
                {
                    groupA.Add(e);
                    boxA = boxA.Union(EntryRect(node, e));
                }
                break;
            }
            if (groupB.Count + rest.Count == _minimum)
            {
                foreach (int e in rest)
                {
                    groupB.Add(e);
                    boxB = boxB.Union(EntryRect(node, e));
                }
                break;
            }
            // Next, the entry that cares most which group it joins.
            int pick = 0;
            int bestGap = -1;
            for (int k = 0; k < rest.Count; k++)
            {
                Rect candidate = EntryRect(node, rest[k]);
                int gap = Math.Abs(boxA.Enlargement(candidate) - boxB.Enlargement(candidate));
                if (gap > bestGap)
                {
                    (pick, bestGap) = (k, gap);
                }
            }
            int chosen = rest[pick];
            rest.RemoveAt(pick);
            Rect r = EntryRect(node, chosen);
            int growA = boxA.Enlargement(r);
            int growB = boxB.Enlargement(r);
            bool toA;
            if (growA != growB)
            {
                toA = growA < growB; // the group whose box grows less
            }
            else if (boxA.Area != boxB.Area)
            {
                toA = boxA.Area < boxB.Area; // then the smaller box
            }
            else
            {
                toA = groupA.Count <= groupB.Count; // then the smaller group
            }
            if (toA)
            {
                groupA.Add(chosen);
                boxA = boxA.Union(r);
            }
            else
            {
                groupB.Add(chosen);
                boxB = boxB.Union(r);
            }
        }
        Node sibling = NewNode(node.Leaf);
        node.Entries = groupA;
        sibling.Entries = groupB;
        Show(node);
        Show(sibling);
        return sibling;
    }

    /// <summary>Walk back up: each parent's box grows to cover its children, and takes in the sibling of a split.</summary>
    private void Adjust(Node node, Node? sibling)
    {
        while (node != _root)
        {
            Node parent = node.Parent!;
            if (sibling != null)
            {
                parent.Entries.Add(sibling.Number);
            }
            Show(parent);
            sibling = parent.Entries.Count > _capacity ? Split(parent) : null;
            node = parent;
        }
        if (sibling != null)
        {
            // The root split: a new root above the two halves makes the tree one level taller.
            _t.Note("The root split: a new root holds the two halves, and every leaf is one level deeper");
            Node root = NewNode(false);
            root.Entries = [node.Number, sibling.Number];
            _root = root;
            Show(root);
            _tree.Pointer("root", root.Box);
        }
    }

    /// <summary>Recompute a node's box from its entries and redraw it, in the plane and in the tree.</summary>
    private void Show(Node node)
    {
        Rect box = EntryRect(node, node.Entries[0]);
        for (int k = 1; k < node.Entries.Count; k++)
        {
            box = box.Union(EntryRect(node, node.Entries[k]));
        }
        node.Mbr = box;
        if (!node.Leaf)
        {
            foreach (int e in node.Entries)
            {
                _nodes[e].Parent = node;
            }
        }
        _plane.Path(node.Name, box.Corners(), closed: true, state: "frontier");
        node.Box.SetChildren(node.Entries.Select(e => EntryBox(node, e)).ToList());
    }

    // -- search ----------------------------------------------------------------------

    /// <summary>Every rectangle that meets q: only nodes whose box meets q are opened.</summary>
    public List<int> Search(Rect q)
    {
        ClearMarks();
        _t.Note("Search: open only the nodes whose box meets the query");
        _plane.Path("query", q.Corners(), closed: true, state: "target");
        var found = new List<int>();
        Mark(_root.Box, "active");
        Search(_root, q, found);
        _found = found;
        _t.Set("found", found.Count);
        return found;
    }

    private void Search(Node node, Rect q, List<int> found)
    {
        foreach (int e in node.Entries)
        {
            Rect r = EntryRect(node, e);
            if (!r.Overlaps(q))
            {
                Mark(EntryBox(node, e), "rejected"); // nothing inside this box can meet q
                if (node.Leaf)
                {
                    _plane.Mark(_points[e], "rejected");
                }
                else
                {
                    _skipped.Add(_nodes[e]);
                    _plane.Path(_nodes[e].Name, r.Corners(), closed: true, state: "rejected");
                }
            }
            else if (node.Leaf)
            {
                Mark(_items[e], "path");
                _plane.Mark(_points[e], "path");
                _plane.Path(RectName(e), r.Corners(), closed: true, state: "path");
                found.Add(e);
            }
            else
            {
                Mark(_nodes[e].Box, "active");
                Search(_nodes[e], q, found);
            }
        }
    }

    private void Mark(TracedNode box, string state)
    {
        box.Mark(state);
        _marked.Add(box);
    }

    /// <summary>Undo what the last operation marked, in the tree and in the plane.</summary>
    private void ClearMarks()
    {
        foreach (TracedNode box in _marked)
        {
            box.Mark("idle");
        }
        _marked.Clear();
        if (_found.Count > 0 || _skipped.Count > 0)
        {
            _plane.MarkAll(_points, "idle");
        }
        foreach (int e in _found)
        {
            _plane.Path(RectName(e), _rects[e].Corners(), closed: true);
        }
        foreach (Node node in _skipped)
        {
            _plane.Path(node.Name, node.Mbr.Corners(), closed: true, state: "frontier");
        }
        _found = [];
        _skipped.Clear();
    }

    private static Rect ToRect(JsonElement r) => new(r[0].GetInt32(), r[1].GetInt32(), r[2].GetInt32(), r[3].GetInt32());

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("plane", input.GetProperty("plane"));
        var tree = new RTree(t, plane, input.GetProperty("capacity").GetInt32());
        foreach (JsonElement r in input.GetProperty("rectangles").EnumerateArray())
        {
            tree.Insert(ToRect(r));
        }
        foreach (JsonElement q in input.GetProperty("searches").EnumerateArray())
        {
            tree.Search(ToRect(q));
        }
    }
}

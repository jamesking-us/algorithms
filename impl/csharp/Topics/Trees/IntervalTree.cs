// An interval tree: a binary search tree of intervals in which every node knows the largest end point below it.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// Closed intervals <c>[low, high]</c> of integers, with queries for the ones that overlap a given interval.
/// The tree is a binary search tree ordered by <c>low</c> (and by <c>high</c> among equal lows). Each
/// node also stores <c>max</c>: the largest <c>high</c> among the intervals in its subtree. That one
/// number lets a query rule out a whole subtree without looking inside it.
/// Nothing here rebalances the tree: the intervals are expected in an order that keeps it
/// shallow. A real one adds <c>max</c> to a red-black tree and repairs it in every rotation.
/// </summary>
public sealed class IntervalTree(Tracer t)
{
    private const int Low = 0;  // where a node keeps the two ends of its interval
    private const int High = 1;

    private readonly Tracer _t = t;
    private readonly TracedNodes _nodes = t.Nodes("tree", "tree");
    private readonly List<int> _maxes = [];  // the largest end point in each node's subtree, by node id
    private readonly List<TracedNode> _marked = [];  // nodes still marked by the last query
    private TracedNode? _root;

    public TracedNode? Root => _root;

    /// <summary>How an interval is written in captions.</summary>
    private static string Show(int low, int high) => $"[{low}, {high}]";

    /// <summary>Add an interval as a leaf and raise <c>max</c> on the way back up. False if it was already there.</summary>
    public bool Insert(int low, int high)
    {
        ClearMarks();
        if (_root is null)
        {
            _root = Create(low, high);
            _nodes.Pointer("root", _root);
            return true;
        }
        // Walk down as in any binary search tree, remembering the path.
        var path = new List<TracedNode>();
        bool goesLeft = false;
        TracedNode? cur = _root;
        while (cur is not null)
        {
            _nodes.Pointer("cur", cur);
            int start = cur.Key(Low);
            int end = cur.PeekKey(High);
            if (low == start && high == end)
            {
                _nodes.Drop("cur");
                return false;
            }
            path.Add(cur);
            goesLeft = low < start || (low == start && high < end);
            cur = goesLeft ? cur.Left : cur.Right;
        }
        TracedNode node = Create(low, high);
        if (goesLeft)
        {
            path[^1].SetLeft(node);
        }
        else
        {
            path[^1].SetRight(node);
        }
        _nodes.Drop("cur");

        // Every node on the path has the new interval below it. Once one already reaches as far, so do all above it.
        while (path.Count > 0 && MaxOf(path[^1]) < high)
        {
            TracedNode above = path[^1];
            path.RemoveAt(path.Count - 1);
            _maxes[above.Id] = high;
            above.Note($"max {high}");
        }
        return true;
    }

    /// <summary>One stored interval that overlaps <c>[low, high]</c>, or null. A single walk down the tree.</summary>
    public TracedNode? FindOverlap(int low, int high)
    {
        ClearMarks();
        if (_root is null)
        {
            return null;
        }
        _t.Set("query", Show(low, high));
        TracedNode? cur = _root;
        TracedNode? found = null;
        while (cur is not null && found is null)
        {
            _nodes.Pointer("cur", cur);
            int start = cur.Key(Low);
            int end = cur.Key(High);
            if (start <= high && low <= end)
            {
                found = cur;
            }
            else if (cur.Left is not null && MaxOf(cur.Left) >= low)
            {
                // Something on the left ends at or after `low`. If even that does not overlap, it starts
                // after `high`, and everything on the right starts later still.
                if (cur.Right is not null)
                {
                    _t.Note($"The left subtree reaches {MaxOf(cur.Left)}, as far as the query: "
                        + "if nothing there overlaps, nothing on the right can, so the right subtree is skipped");
                    Reject(cur.Right);
                }
                cur = cur.Left;
            }
            else
            {
                if (cur.Left is not null)
                {
                    _t.Note($"The left subtree reaches only {MaxOf(cur.Left)}: "
                        + $"every interval there ends before {low}, so the whole subtree is skipped");
                    Reject(cur.Left);
                }
                cur = cur.Right;
            }
        }
        if (found is not null)
        {
            _t.Note($"{Show(found.PeekKey(Low), found.PeekKey(High))} overlaps {Show(low, high)}");
            Accept(found);
        }
        else
        {
            _t.Note($"The walk fell off the tree: nothing overlaps {Show(low, high)}");
        }
        _nodes.Drop("cur");
        return found;
    }

    /// <summary>Every stored interval that overlaps <c>[low, high]</c>, in increasing order of <c>low</c>.</summary>
    public List<TracedNode> FindAll(int low, int high)
    {
        ClearMarks();
        var found = new List<TracedNode>();
        if (_root is null)
        {
            return found;
        }
        _t.Set("query", Show(low, high));
        Collect(_root, low, high, found);
        _nodes.Drop("cur");
        _t.Set("overlaps", found.Count);
        return found;
    }

    /// <summary>Add the overlapping intervals of this subtree to <c>found</c>, in order, skipping what cannot overlap.</summary>
    private void Collect(TracedNode? node, int low, int high, List<TracedNode> found)
    {
        if (node is null)
        {
            return;
        }
        if (MaxOf(node) < low)
        {
            _t.Note($"The subtree under {Show(node.PeekKey(Low), node.PeekKey(High))} reaches only "
                + $"{MaxOf(node)}: every interval in it ends before {low}, so it is skipped");
            Reject(node);
            return;
        }
        Collect(node.Left, low, high, found);
        _nodes.Pointer("cur", node);
        int start = node.Key(Low);
        int end = node.Key(High);
        if (start <= high && low <= end)
        {
            Accept(node);
            found.Add(node);
        }
        if (start <= high)
        {
            Collect(node.Right, low, high, found);
        }
        else if (node.Right is not null)
        {
            _t.Note($"{Show(start, end)} starts after {high}, and everything to its right starts later still: "
                + "the right subtree is skipped");
            Reject(node.Right);
        }
    }

    /// <summary>A new leaf holding the two ends of its interval. The largest end point below it is its own.</summary>
    private TracedNode Create(int low, int high)
    {
        _maxes.Add(high);
        TracedNode node = _nodes.CreateKeys([low, high]);
        node.Note($"max {high}");
        return node;
    }

    public int MaxOf(TracedNode node) => _maxes[node.Id];

    /// <summary>Mark a node whose interval is part of the answer.</summary>
    private void Accept(TracedNode node)
    {
        node.Mark("path");
        _marked.Add(node);
    }

    /// <summary>Mark the top of a subtree that a query ruled out without entering it.</summary>
    private void Reject(TracedNode node)
    {
        node.Mark("rejected");
        _marked.Add(node);
    }

    /// <summary>Remove the marks the last query left.</summary>
    private void ClearMarks()
    {
        foreach (TracedNode node in _marked)
        {
            node.Mark("idle");
        }
        _marked.Clear();
    }

    /// <summary>The intervals in increasing order, untraced.</summary>
    public List<(int Low, int High)> ToList()
    {
        var intervals = new List<(int Low, int High)>();
        var stack = new Stack<TracedNode>();
        TracedNode? node = _root;
        while (stack.Count > 0 || node is not null)
        {
            while (node is not null)
            {
                stack.Push(node);
                node = node.Left;
            }
            node = stack.Pop();
            intervals.Add((node.PeekKey(Low), node.PeekKey(High)));
            node = node.Right;
        }
        return intervals;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var tree = new IntervalTree(t);
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string name = operation[0].GetString()!;
            int low = operation[1].GetInt32();
            int high = operation[2].GetInt32();
            switch (name)
            {
                case "insert":
                    tree.Insert(low, high);
                    break;
                case "find_overlap":
                    tree.FindOverlap(low, high);
                    break;
                case "find_all":
                    tree.FindAll(low, high);
                    break;
            }
        }
    }
}

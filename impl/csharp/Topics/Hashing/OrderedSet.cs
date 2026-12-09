// An ordered set: a set that keeps its keys in order, so it can answer "what is the nearest key?".
using System.Text.Json;
using Algoviz;

namespace Topics.Hashing;

/// <summary>
/// A set of integers kept in a binary search tree.
/// A hash set can only say whether a key is present. This one can also find the smallest
/// and largest keys, the nearest key on either side of a value, and every key in a range.
/// </summary>
public sealed class OrderedIntSet(Tracer t)
{
    private readonly TracedNodes _nodes = t.Nodes("tree", "tree");
    private TracedNode? _root;
    private readonly List<TracedNode> _shown = []; // nodes marked by the last range query
    private bool _bestShown;

    public int Count { get; private set; }

    /// <summary>Take down what the previous query left on screen.</summary>
    private void Tidy()
    {
        if (_bestShown)
        {
            _nodes.Drop("best");
            _bestShown = false;
        }
        foreach (TracedNode node in _shown)
        {
            node.Mark("idle");
        }
        _shown.Clear();
    }

    /// <summary>Add a key. Returns false if it was already there.</summary>
    public bool Add(int key)
    {
        Tidy();
        if (_root is null)
        {
            _root = _nodes.Create(key);
            _nodes.Pointer("root", _root);
            Count++;
            return true;
        }
        TracedNode cur = _root;
        while (true)
        {
            _nodes.Pointer("cur", cur);
            int here = cur.Value();
            if (key == here)
            {
                _nodes.Drop("cur");
                return false;
            }
            if (key < here)
            {
                if (cur.Left is null)
                {
                    cur.SetLeft(_nodes.Create(key));
                    break;
                }
                cur = cur.Left;
            }
            else
            {
                if (cur.Right is null)
                {
                    cur.SetRight(_nodes.Create(key));
                    break;
                }
                cur = cur.Right;
            }
        }
        _nodes.Drop("cur");
        Count++;
        return true;
    }

    public bool Contains(int key)
    {
        Tidy();
        TracedNode? cur = _root;
        bool found = false;
        while (cur is not null && !found)
        {
            _nodes.Pointer("cur", cur);
            int here = cur.Value();
            if (key == here)
            {
                found = true;
            }
            else if (key < here)
            {
                cur = cur.Left;
            }
            else
            {
                cur = cur.Right;
            }
        }
        if (_root is not null)
        {
            _nodes.Drop("cur");
        }
        return found;
    }

    /// <summary>The smallest key: keep going left. Null if the set is empty.</summary>
    public int? First()
    {
        Tidy();
        if (_root is null)
        {
            return null;
        }
        TracedNode cur = _root;
        _nodes.Pointer("cur", cur);
        while (cur.Left is not null)
        {
            cur = cur.Left;
            _nodes.Pointer("cur", cur);
        }
        int key = cur.Value();
        _nodes.Drop("cur");
        return key;
    }

    /// <summary>The largest key: keep going right. Null if the set is empty.</summary>
    public int? Last()
    {
        Tidy();
        if (_root is null)
        {
            return null;
        }
        TracedNode cur = _root;
        _nodes.Pointer("cur", cur);
        while (cur.Right is not null)
        {
            cur = cur.Right;
            _nodes.Pointer("cur", cur);
        }
        int key = cur.Value();
        _nodes.Drop("cur");
        return key;
    }

    /// <summary>The largest key that is x or smaller, or null if every key is larger.</summary>
    public int? Floor(int x)
    {
        Tidy();
        TracedNode? best = null;
        TracedNode? cur = _root;
        while (cur is not null)
        {
            _nodes.Pointer("cur", cur);
            int here = cur.Value();
            if (here > x)
            {
                cur = cur.Left; // too large, and so is everything to its right
            }
            else
            {
                // Small enough. Anything better is larger than this key, so it is to the right.
                best = cur;
                _nodes.Pointer("best", best);
                _bestShown = true;
                if (here == x)
                {
                    break;
                }
                cur = cur.Right;
            }
        }
        if (_root is not null)
        {
            _nodes.Drop("cur");
        }
        return best?.Peek();
    }

    /// <summary>The smallest key that is x or larger, or null if every key is smaller.</summary>
    public int? Ceiling(int x)
    {
        Tidy();
        TracedNode? best = null;
        TracedNode? cur = _root;
        while (cur is not null)
        {
            _nodes.Pointer("cur", cur);
            int here = cur.Value();
            if (here < x)
            {
                cur = cur.Right; // too small, and so is everything to its left
            }
            else
            {
                // Large enough. Anything better is smaller than this key, so it is to the left.
                best = cur;
                _nodes.Pointer("best", best);
                _bestShown = true;
                if (here == x)
                {
                    break;
                }
                cur = cur.Left;
            }
        }
        if (_root is not null)
        {
            _nodes.Drop("cur");
        }
        return best?.Peek();
    }

    /// <summary>Append every key from low to high, in increasing order, to the output.</summary>
    public void Range(int low, int high, TracedList output)
    {
        Tidy();
        Collect(_root, low, high, output);
    }

    private void Collect(TracedNode? node, int low, int high, TracedList output)
    {
        if (node is null)
        {
            return;
        }
        t.Enter("collect", [("node", node.Peek())]);
        int here = node.Value();
        if (low < here)
        {
            Collect(node.Left, low, high, output); // the left subtree may hold keys in the range
        }
        if (low <= here && here <= high)
        {
            output.Append(here);
            node.Mark("path");
            _shown.Add(node);
        }
        if (here < high)
        {
            Collect(node.Right, low, high, output); // and so may the right
        }
        t.Exit();
    }
}

public static class OrderedSet
{
    public static void Run(JsonElement input, Tracer t)
    {
        var keys = new OrderedIntSet(t);
        TracedList? result = null;
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            switch (operation[0].GetString())
            {
                case "add":
                    keys.Add(operation[1].GetInt32());
                    break;
                case "contains":
                    keys.Contains(operation[1].GetInt32());
                    break;
                case "first":
                {
                    int? key = keys.First();
                    t.Note(key is null ? "The set is empty" : $"The smallest key is {key}");
                    break;
                }
                case "last":
                {
                    int? key = keys.Last();
                    t.Note(key is null ? "The set is empty" : $"The largest key is {key}");
                    break;
                }
                case "floor":
                {
                    int x = operation[1].GetInt32();
                    int? key = keys.Floor(x);
                    t.Note(key is null ? $"No key is {x} or smaller" : $"The largest key that is {x} or smaller is {key}");
                    break;
                }
                case "ceiling":
                {
                    int x = operation[1].GetInt32();
                    int? key = keys.Ceiling(x);
                    t.Note(key is null ? $"No key is {x} or larger" : $"The smallest key that is {x} or larger is {key}");
                    break;
                }
                case "range":
                    result ??= t.List("result");
                    keys.Range(operation[1].GetInt32(), operation[2].GetInt32(), result);
                    break;
            }
        }
    }
}

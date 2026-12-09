// A binomial heap: a min-heap kept as a list of binomial trees, merged the way binary numbers are added.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// A min-heap of integers as a forest of binomial trees, at most one of each degree.
///
/// The binomial tree B0 is one node; Bk is two copies of B(k-1), the root of one made the first
/// child of the root of the other. So Bk has 2^k nodes and its root has k children. A heap of n
/// values has a tree Bk exactly when bit k of n is 1. Every tree is heap-ordered: a parent is
/// never larger than its children. The roots hang under the heap's head, in increasing degree,
/// and each is labelled with its tree's name.
/// </summary>
public sealed class BinomialHeap(Tracer t, TracedNodes nodes, string label)
{
    private readonly Tracer _t = t;
    private readonly TracedNodes _nodes = nodes;
    private readonly string _label = label;

    public TracedNode Head { get; } = nodes.Create(0, label);
    public List<TracedNode> Roots { get; private set; } = [];
    public int Size { get; set; }

    /// <summary>The number written in base 2.</summary>
    public static string Binary(int n)
    {
        string digits = "";
        while (n > 0)
        {
            digits = (n % 2) + digits;
            n /= 2;
        }
        return digits.Length > 0 ? digits : "0";
    }

    public void ShowSize()
    {
        _t.Set($"size of {_label}", Size);
        _t.Set("in binary", Binary(Size));
    }

    /// <summary>A new value is a heap of one node, B0: add it as binary numbers are added, carrying.</summary>
    public void Insert(int key)
    {
        TracedNode node = _nodes.Create(key);
        node.Note("B0");
        Union([node], null);
        Size++;
        ShowSize();
    }

    /// <summary>The root with the smallest key: the minimum is always a root.</summary>
    public TracedNode? Minimum()
    {
        TracedNode? best = null;
        int bestKey = 0;
        foreach (TracedNode root in Roots)
        {
            int key = root.Value();
            if (best is null || key < bestKey)
            {
                best = root;
                bestKey = key;
                _nodes.Pointer("min", best);
            }
        }
        return best;
    }

    /// <summary>Remove the smallest root. Its children, youngest first, form a heap of their own: add it back.</summary>
    public int? ExtractMin()
    {
        if (Roots.Count == 0)
        {
            _t.Note("The heap is empty: nothing to extract");
            return null;
        }
        TracedNode best = Minimum()!;
        int key = best.Peek();
        _t.Set("extracted", key);
        Roots.Remove(best);
        Head.SetChildren(Roots);
        // The children of a Bk root are B(k-1), ..., B0: reversed, they are a heap in increasing degree.
        List<TracedNode> children = best.Children();
        children.Reverse();
        TracedNode rest = _nodes.Create(0, "H'");
        best.SetChildren([]);
        rest.SetChildren(children);
        for (int k = 0; k < children.Count; k++)
        {
            children[k].Note($"B{k}");
        }
        _nodes.Free(best);
        Size--;
        Union(children, rest);
        ShowSize();
        return key;
    }

    /// <summary>Take in the trees of another heap: merge the two root lists by degree, then link equal pairs.</summary>
    public void Union(List<TracedNode> others, TracedNode? otherHead)
    {
        var merged = new List<TracedNode>();
        int i = 0, j = 0;
        while (i < Roots.Count || j < others.Count)
        {
            if (j == others.Count || (i < Roots.Count && Roots[i].ChildCount <= others[j].ChildCount))
            {
                merged.Add(Roots[i++]);
            }
            else
            {
                merged.Add(others[j++]);
            }
        }
        Roots = merged;
        Head.SetChildren(Roots);
        if (otherHead is not null)
        {
            _nodes.Free(otherHead);
        }

        // Now each degree occurs at most twice, or three times when a carry arrives. Walk the list,
        // and wherever two neighbours have the same degree, link them into one tree of the next
        // degree: that tree is the carry.
        i = 0;
        while (i + 1 < Roots.Count)
        {
            TracedNode x = Roots[i];
            TracedNode after = Roots[i + 1];
            _nodes.Pointer("x", x);
            int degree = x.ChildCount;
            if (degree != after.ChildCount)
            {
                i++; // a single tree of this degree: the bit is 1, no carry
            }
            else if (i + 2 < Roots.Count && Roots[i + 2].ChildCount == degree)
            {
                i++; // three of this degree: keep the first, link the other two
            }
            else
            {
                int xKey = x.Value();
                int afterKey = after.Value();
                if (xKey <= afterKey)
                {
                    Link(after, x);
                    Roots.RemoveAt(i + 1);
                }
                else
                {
                    Link(x, after);
                    Roots.RemoveAt(i);
                }
                Head.SetChildren(Roots);
            }
        }
        _nodes.Drop("x");
    }

    /// <summary>Two trees Bk become one B(k+1): the root with the larger key becomes the first child of the other.</summary>
    private void Link(TracedNode child, TracedNode root)
    {
        int degree = root.ChildCount;
        _t.Note($"Two B{degree} trees: link them into one B{degree + 1}, with the smaller key on top");
        root.SetChildren([child, .. root.Children()]);
        child.Note("");
        root.Note($"B{root.ChildCount}");
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedNodes nodes = t.Nodes("heap", "tree");
        bool two = input.TryGetProperty("second", out JsonElement second);
        var heap = new BinomialHeap(t, nodes, two ? "H1" : "H");
        foreach (JsonElement key in input.GetProperty("first").EnumerateArray())
        {
            heap.Insert(key.GetInt32());
        }
        BinomialHeap? other = null;
        if (two)
        {
            other = new BinomialHeap(t, nodes, "H2");
            foreach (JsonElement key in second.EnumerateArray())
            {
                other.Insert(key.GetInt32());
            }
        }
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            string? name = operation[0].GetString();
            if (name == "insert")
            {
                heap.Insert(operation[1].GetInt32());
            }
            else if (name == "extract_min")
            {
                heap.ExtractMin();
            }
            else if (name == "union" && other is not null)
            {
                t.Note($"Union: {other.Size} values join {heap.Size}, as {Binary(other.Size)} + {Binary(heap.Size)} in binary");
                heap.Union(other.Roots, other.Head);
                heap.Size += other.Size;
                heap.ShowSize();
            }
        }
    }
}

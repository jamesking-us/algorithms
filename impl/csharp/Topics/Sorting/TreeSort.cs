// Tree sort: insert every value into a binary search tree, then read the tree back in order.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class TreeSort
{
    public static void Sort(TracedArray a, Tracer t)
    {
        TracedNodes nodes = t.Nodes("tree", "tree");
        t.Note("Insert each value into a binary search tree: smaller to the left, equal or larger to the right");
        TracedNode? root = null;
        for (int i = 0; i < a.Length; i++)
        {
            a.Pointer("next", i);
            int value = a.Get(i);
            root = Insert(nodes, root, value);
            a.Mark(i, "visited");
        }
        a.Pointer("next", -1);
        t.Note("Walk the tree in order (left subtree, node, right subtree) and write each value back");
        WriteInOrder(a, nodes, root, 0);
        if (root is not null)
        {
            nodes.Drop("cur");
        }
    }

    /// <summary>Add value below root, as a new leaf. Equal values go right, so the sort is stable. Returns the root.</summary>
    private static TracedNode Insert(TracedNodes nodes, TracedNode? root, int value)
    {
        if (root is null)
        {
            root = nodes.Create(value);
            nodes.Pointer("root", root);
            return root;
        }
        TracedNode cur = root;
        while (true)
        {
            nodes.Pointer("cur", cur);
            if (value < cur.Value())
            {
                if (cur.Left is null)
                {
                    cur.SetLeft(nodes.Create(value));
                    break;
                }
                cur = cur.Left;
            }
            else
            {
                if (cur.Right is null)
                {
                    cur.SetRight(nodes.Create(value));
                    break;
                }
                cur = cur.Right;
            }
        }
        nodes.Drop("cur");
        return root;
    }

    /// <summary>Write the subtree's values into a from position k, smallest first. Returns the next free position.</summary>
    private static int WriteInOrder(TracedArray a, TracedNodes nodes, TracedNode? node, int k)
    {
        if (node is null)
        {
            return k;
        }
        k = WriteInOrder(a, nodes, node.Left, k);
        nodes.Pointer("cur", node);
        int value = node.Value();
        a.Set(k, value);
        a.Mark(k, "done");
        node.Mark("done");
        return WriteInOrder(a, nodes, node.Right, k + 1);
    }

    public static void Run(JsonElement input, Tracer t) => Sort(t.Array("a", input.GetProperty("values")), t);
}

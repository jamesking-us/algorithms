// Binary tree traversals: the four standard orders in which to visit every node of a tree.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

public sealed class BinaryTreeTraversals
{
    private readonly Tracer _t;
    private readonly TracedNodes _nodes;
    private readonly TracedList _order;
    private readonly TracedNode? _root;

    /// <summary>Build the tree from its level order, with null wherever a child is missing.</summary>
    public BinaryTreeTraversals(Tracer t, JsonElement values)
    {
        _t = t;
        _nodes = t.Nodes("tree", "tree");
        _order = t.List("order");
        int count = values.GetArrayLength();
        if (count == 0 || values[0].ValueKind == JsonValueKind.Null)
        {
            return;
        }
        _root = _nodes.Create(values[0].GetInt32());
        _nodes.Pointer("root", _root);
        var parents = new Queue<TracedNode>();  // nodes whose children have not been read yet
        parents.Enqueue(_root);
        int i = 1;
        while (i < count && parents.Count > 0)
        {
            TracedNode parent = parents.Dequeue();
            if (values[i].ValueKind != JsonValueKind.Null)
            {
                TracedNode child = _nodes.Create(values[i].GetInt32());
                parent.SetLeft(child);
                parents.Enqueue(child);
            }
            i++;
            if (i < count && values[i].ValueKind != JsonValueKind.Null)
            {
                TracedNode child = _nodes.Create(values[i].GetInt32());
                parent.SetRight(child);
                parents.Enqueue(child);
            }
            i++;
        }
    }

    public TracedNode? Root => _root;

    /// <summary>Write the node's value to the output.</summary>
    public void Visit(TracedNode node)
    {
        int value = node.Value();
        _order.Append(value);
        node.Mark("visited");
    }

    /// <summary>The node first, then everything to its left, then everything to its right.</summary>
    public void Preorder(TracedNode? node)
    {
        if (node is null)
        {
            return;
        }
        _t.Enter("preorder", [("node", node.Peek())]);
        node.Mark("active");
        Visit(node);
        Preorder(node.Left);
        Preorder(node.Right);
        _t.Exit();
    }

    /// <summary>Everything to the left, then the node, then everything to its right.</summary>
    public void Inorder(TracedNode? node)
    {
        if (node is null)
        {
            return;
        }
        _t.Enter("inorder", [("node", node.Peek())]);
        node.Mark("active");
        Inorder(node.Left);
        Visit(node);
        Inorder(node.Right);
        _t.Exit();
    }

    /// <summary>Everything to the left, then everything to the right, and the node last.</summary>
    public void Postorder(TracedNode? node)
    {
        if (node is null)
        {
            return;
        }
        _t.Enter("postorder", [("node", node.Peek())]);
        node.Mark("active");
        Postorder(node.Left);
        Postorder(node.Right);
        Visit(node);
        _t.Exit();
    }

    /// <summary>Level by level from the top, each level from left to right.</summary>
    public void Levelorder()
    {
        if (_root is null)
        {
            return;
        }
        TracedQueue queue = _t.Queue("queue");  // shows the values of the waiting nodes
        var waiting = new Queue<TracedNode>();  // the waiting nodes themselves, in the same order
        waiting.Enqueue(_root);
        queue.Push(_root.Peek());
        _root.Mark("frontier");
        while (waiting.Count > 0)
        {
            TracedNode node = waiting.Dequeue();
            queue.Pop();
            Visit(node);
            foreach (TracedNode? child in new[] { node.Left, node.Right })
            {
                if (child is not null)
                {
                    waiting.Enqueue(child);
                    queue.Push(child.Peek());
                    child.Mark("frontier");
                }
            }
        }
    }

    /// <summary>Run one traversal by name and return the values in the order they were visited.</summary>
    public int[] Traverse(string name)
    {
        switch (name)
        {
            case "preorder":
                _t.Note("Pre-order: visit the node, then its left subtree, then its right subtree");
                Preorder(_root);
                break;
            case "inorder":
                _t.Note("In-order: visit the left subtree, then the node, then its right subtree");
                Inorder(_root);
                break;
            case "postorder":
                _t.Note("Post-order: visit the left subtree, then the right subtree, then the node");
                Postorder(_root);
                break;
            case "levelorder":
                _t.Note("Level order: visit the nodes in the order they join the queue");
                Levelorder();
                break;
        }
        return _order.ToArray();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var tree = new BinaryTreeTraversals(t, input.GetProperty("tree"));
        tree.Traverse(input.GetProperty("traversal").GetString()!);
    }
}

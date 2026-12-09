// Huffman coding: give frequent symbols short codes by joining the two lightest trees until one is left.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class HuffmanCoding
{
    /// <summary>
    /// Join the trees of a forest, two at a time, into one Huffman tree and return its root.
    /// Every symbol starts as a tree of one leaf that weighs its frequency. There must be at least one symbol.
    /// </summary>
    public static TracedNode BuildTree(string symbols, int[] frequencies, TracedNodes forest, Tracer t)
    {
        var made = new List<TracedNode>(); // every node by its number, which is the order of creation
        TracedPriorityQueue pending = t.PriorityQueue("pending"); // node numbers, lightest tree first; ties go to the older node
        for (int k = 0; k < symbols.Length; k++)
        {
            TracedNode leaf = forest.Create(frequencies[k], symbols[k].ToString());
            leaf.Note(frequencies[k].ToString());
            made.Add(leaf);
            pending.Push(leaf.Id, frequencies[k]);
        }

        while (pending.Count > 1)
        {
            TracedNode first = made[pending.Pop()];
            int lighter = first.Value();
            TracedNode second = made[pending.Pop()];
            int heavier = second.Value();
            TracedNode parent = forest.Create(lighter + heavier); // the two lightest trees become one
            parent.SetLeft(first);
            parent.SetRight(second);
            made.Add(parent);
            pending.Push(parent.Id, lighter + heavier);
        }
        TracedNode root = made[pending.Pop()];
        forest.Pointer("root", root);
        return root;
    }

    /// <summary>Read the codes off the tree: a step to the left is a 0, a step to the right is a 1.</summary>
    public static void AssignCodes(TracedNode node, string code, Dictionary<char, string> codes, string symbols)
    {
        if (node.Left is null) // a leaf: the path that led here is its symbol's code
        {
            if (code.Length == 0) code = "0"; // a lone symbol still needs one bit
            codes[symbols[node.Id]] = code;
            node.Note(code);
            node.Mark("done");
            return;
        }
        AssignCodes(node.Left, code + "0", codes, symbols);
        AssignCodes(node.Right!, code + "1", codes, symbols);
    }

    /// <summary>
    /// Return the code of every symbol and the message written in those codes.
    /// The message may use only the given symbols.
    /// </summary>
    public static (Dictionary<char, string> Codes, string Encoded) Huffman(string symbols, int[] frequencies,
        string message, Tracer t)
    {
        TracedNodes forest = t.Nodes("tree", "tree");
        TracedNode root = BuildTree(symbols, frequencies, forest, t);
        var codes = new Dictionary<char, string>();
        AssignCodes(root, "", codes, symbols);

        int total = 0; // the bits needed for a text in which every symbol appears as often as its frequency says
        int fixedLength = 0; // the same text with a code of equal length for every symbol
        int width = 1;
        while ((1 << width) < symbols.Length)
        {
            width++;
        }
        for (int k = 0; k < symbols.Length; k++)
        {
            total += frequencies[k] * codes[symbols[k]].Length;
            fixedLength += frequencies[k] * width;
        }
        t.Set("bits", total);
        t.Set("fixed-length bits", fixedLength);

        TracedText text = t.Text("text", message);
        TracedText code = t.Text("code", "");
        for (int i = 0; i < text.Length; i++)
        {
            char symbol = text.Get(i);
            code.Append(codes[symbol]);
        }
        return (codes, code.ToString());
    }

    public static void Run(JsonElement input, Tracer t) =>
        Huffman(
            input.GetProperty("symbols").GetString()!,
            input.GetProperty("frequencies").EnumerateArray().Select(v => v.GetInt32()).ToArray(),
            input.GetProperty("message").GetString()!,
            t);
}

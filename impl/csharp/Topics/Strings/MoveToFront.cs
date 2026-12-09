// Move-to-front coding: replace each character by its place in a list of symbols, then move it to the front.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

public static class MoveToFront
{
    /// <summary>A linked list of the symbols in the given order. Returns its head.</summary>
    public static TracedNode SymbolList(string alphabet, TracedNodes symbols)
    {
        TracedNode head = symbols.Create(alphabet[0], alphabet[0].ToString());
        TracedNode last = head;
        foreach (char ch in alphabet[1..])
        {
            TracedNode node = symbols.Create(ch, ch.ToString());
            last.SetNext(node);
            last = node;
        }
        symbols.Pointer("head", head);
        return head;
    }

    /// <summary>Unlink node, which follows before, and link it in at the front. Returns the new head.</summary>
    private static TracedNode ToFront(TracedNodes symbols, TracedNode head, TracedNode? before, TracedNode node)
    {
        if (before is null) return head; // it is the head already
        before.SetNext(node.Next);
        node.SetNext(head);
        symbols.Pointer("head", node);
        return node;
    }

    /// <summary>
    /// Write the place of each character in the list, which changes as it goes. Returns the list's final head.
    /// The places are written as digits, so the list may hold at most ten symbols.
    /// </summary>
    public static TracedNode Encode(TracedText source, TracedNodes symbols, TracedNode head, TracedText output)
    {
        for (int i = 0; i < source.Length; i++)
        {
            char ch = source.Get(i);
            TracedNode? before = null;
            TracedNode node = head;
            int index = 0;
            symbols.Pointer("cur", node);
            while (node.Value() != ch) // walk down the list until the character is found
            {
                before = node;
                node = node.Next!;
                index++;
                symbols.Pointer("cur", node);
            }
            output.Append(index.ToString());
            head = ToFront(symbols, head, before, node);
            source.Mark(i, "done");
        }
        symbols.Drop("cur");
        return head;
    }

    /// <summary>Undo the coding with a list that starts the same way and makes exactly the same moves.</summary>
    public static string Decode(TracedText output, TracedNodes symbols, TracedNode head, TracedText decoded)
    {
        for (int k = 0; k < output.Length; k++)
        {
            int index = output.Get(k) - '0';
            TracedNode? before = null;
            TracedNode node = head;
            symbols.Pointer("cur", node);
            for (int step = 0; step < index; step++)
            {
                before = node;
                node = node.Next!;
                symbols.Pointer("cur", node);
            }
            decoded.Append(((char)node.Value()).ToString());
            head = ToFront(symbols, head, before, node);
        }
        symbols.Drop("cur");
        return decoded.ToString();
    }

    /// <summary>Free every node of the list.</summary>
    public static void Release(TracedNodes symbols, TracedNode head)
    {
        symbols.Drop("head");
        TracedNode? node = head;
        while (node is not null)
        {
            TracedNode? after = node.Next;
            symbols.Free(node);
            node = after;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Encoded");
        TracedText source = t.Text("input", input.GetProperty("text").GetString()!);
        TracedText output = t.Text("output", "");
        output.Align(source, 0);
        // A real coder starts with all 256 byte values.
        string alphabet = new string(source.ToString().Distinct().OrderBy(ch => ch, Comparer<char>.Default).ToArray());
        TracedNodes symbols = t.Nodes("symbols", "list");
        TracedNode head = Encode(source, symbols, SymbolList(alphabet, symbols), output);
        int zeros = output.ToString().Count(ch => ch == '0');
        t.Note($"Zeros, each the same character as the one before: {zeros} of {output.Length}");
        Release(symbols, head);
        t.Note("The decoder starts from the same list as the encoder did");
        TracedText decoded = t.Text("decoded", "");
        Decode(output, symbols, SymbolList(alphabet, symbols), decoded);
        t.Note($"Making the same moves, the decoder got back {decoded}");
    }
}

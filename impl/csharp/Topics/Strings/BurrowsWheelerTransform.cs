// Burrows-Wheeler transform: sort the rotations of a text and keep the last column; undo it with the LF mapping.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

public static class BurrowsWheelerTransform
{
    /// <summary>Ends the text; sorts before every letter and occurs nowhere else.</summary>
    public const char Sentinel = '$';

    private const int Count = 0, Next = 1; // the rows of the table of counts

    /// <summary>
    /// Does the rotation that starts at a sort before the one that starts at b?
    /// The two are compared character by character, wrapping around the end of the text.
    /// The sentinel occurs once, so two different rotations always differ somewhere.
    /// </summary>
    private static bool RotationLess(TracedText text, int a, int b)
    {
        int n = text.Length;
        for (int k = 0; k < n; k++)
        {
            if (!text.Equal((a + k) % n, text, (b + k) % n)) return text.Peek((a + k) % n) < text.Peek((b + k) % n);
        }
        return false;
    }

    private static List<string> Numbers(int n) => Enumerable.Range(0, n).Select(j => j.ToString()).ToList();

    /// <summary>The start of every rotation, in sorted order of the rotations: an insertion sort.</summary>
    public static TracedGrid SortRotations(TracedText text, Tracer t)
    {
        int n = text.Length;
        TracedGrid order = t.Table("order", ["start"], Numbers(n));
        for (int j = 0; j < n; j++) order.Set(0, j, j);
        for (int i = 1; i < n; i++)
        {
            int start = order.Get(0, i);
            int j = i - 1;
            while (j >= 0)
            {
                int other = order.Get(0, j);
                if (!RotationLess(text, start, other)) break;
                order.Set(0, j + 1, other); // the larger rotation moves one place right
                j--;
            }
            order.Set(0, j + 1, start);
        }
        return order;
    }

    /// <summary>Write out the sorted rotations, one row each, and read their last characters.</summary>
    public static TracedText Transform(TracedText text, TracedGrid order, Tracer t)
    {
        int n = text.Length;
        string s = text.ToString();
        var rows = new List<TracedText>();
        for (int j = 0; j < n; j++)
        {
            int start = order.Get(0, j);
            TracedText row = t.Text($"row {j}", s[start..] + s[..start]);
            row.Align(text, 0);
            rows.Add(row);
        }
        TracedText last = t.Text("last", "");
        for (int j = 0; j < n; j++)
        {
            char ch = rows[j].Get(n - 1);
            rows[j].Mark(n - 1, "done");
            last.Append(ch.ToString());
        }
        return last;
    }

    /// <summary>
    /// LF[j] is the row whose rotation is row j's rotation turned one step right.
    /// That rotation starts with row j's last character. Rows that start with the same
    /// character keep the order of the rows they come from, so LF[j] is where that
    /// character's block of rows starts, plus the number of the same character above
    /// row j in the last column: a counting sort of the last column.
    /// </summary>
    public static TracedGrid LfMapping(TracedText last, Tracer t)
    {
        int n = last.Length;
        string alphabet = new string(last.ToString().Distinct().OrderBy(ch => ch, Comparer<char>.Default).ToArray());
        TracedGrid counts = t.Table("counts", ["count", "next"], alphabet.Select(ch => ch.ToString()).ToList());
        for (int j = 0; j < n; j++)
        {
            int column = alphabet.IndexOf(last.Get(j));
            counts.Set(Count, column, counts.Value(Count, column) + 1);
        }
        int above = 0; // rows that start with a smaller character
        for (int column = 0; column < alphabet.Length; column++)
        {
            counts.Set(Next, column, above);
            above += counts.Get(Count, column);
        }
        TracedGrid lf = t.Table("lf", ["LF"], Numbers(n));
        for (int j = 0; j < n; j++)
        {
            int column = alphabet.IndexOf(last.Get(j));
            int row = counts.Get(Next, column);
            lf.Set(0, j, row);
            counts.Set(Next, column, row + 1);
        }
        return lf;
    }

    /// <summary>
    /// Rebuild the text from its last character backwards.
    /// Row 0 starts with the sentinel, so its last character is the last letter of the text.
    /// LF leads to the row that starts with that letter, whose last character comes before it.
    /// </summary>
    public static string Inverse(TracedText last, TracedGrid lf, Tracer t)
    {
        int n = last.Length;
        TracedNodes decoded = t.Nodes("decoded", "list");
        TracedNode? head = null;
        int row = 0;
        for (int k = 0; k < n - 1; k++)
        {
            last.Pointer("row", row);
            char ch = last.Get(row);
            TracedNode node = decoded.Create(ch, ch.ToString());
            if (head is not null) node.SetNext(head); // each character goes in front of those after it
            head = node;
            row = lf.Get(0, row);
        }
        last.Pointer("row", -1);
        return Spelled(head);
    }

    /// <summary>The characters of a list, untraced.</summary>
    private static string Spelled(TracedNode? head)
    {
        string text = "";
        for (TracedNode? node = head; node is not null; node = node.Next) text += (char)node.Peek();
        return text;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Last column");
        TracedText text = t.Text("text", input.GetProperty("text").GetString()!);
        text.Append(Sentinel.ToString());
        TracedGrid order = SortRotations(text, t);
        TracedText last = Transform(text, order, t);
        t.Note($"The transform is {last}: only this is stored");
        TracedGrid lf = LfMapping(last, t);
        string decoded = Inverse(last, lf, t);
        t.Note($"Following LF from row 0 spelled the text from its end: {decoded}");
    }
}

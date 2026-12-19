// Knuth-Plass line breaking: split a paragraph into lines of a given width so that the lines are as even as
// possible, instead of filling each line as full as it will go.
//
// A line of words i..j-1 is as long as their letters plus one space between each pair. Its badness is the
// square of the room left over, except on the last line, which may end short for free. First fit puts each
// word on the current line if it fits and starts a new line if not. Least badness tries every place to
// break: best[j], the least total badness of a paragraph that ends a line after word j, is the smallest
// best[i] + badness(i, j) over every line i..j-1 that fits.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class KnuthPlass
{
    // Alternate lines of a layout in these colours.
    private static readonly string[] LineStates = ["frontier", "tree"];

    /// <summary>The width of a line holding words i..j-1, with one space between neighbours.</summary>
    public static int LineWidth(IReadOnlyList<int> lengths, int i, int j)
    {
        int width = j - i - 1;
        for (int k = i; k < j; k++)
        {
            width += lengths[k];
        }
        return width;
    }

    /// <summary>The square of the space left on a line; the last line may end short for free.</summary>
    public static int Badness(int width, int room, bool last) => last ? 0 : (room - width) * (room - width);

    /// <summary>Fill each line as far as it will go. Returns the index after the last word of every line.</summary>
    public static List<int> FirstFit(TracedArray words, int room)
    {
        var breaks = new List<int>();
        int start = 0, width = 0;
        for (int k = 0; k < words.Length; k++)
        {
            int length = words.Get(k);
            if (k > start && width + 1 + length > room)
            {
                breaks.Add(k); // word k does not fit: the line ends before it
                start = k;
                width = length;
            }
            else
            {
                width = k == start ? length : width + 1 + length;
            }
            words.Range("line", start, k);
        }
        breaks.Add(words.Length);
        words.Range("line", 1, 0);
        return breaks;
    }

    /// <summary>Fill best[j] for every j by trying each line that can end after word j. Returns the chosen line ends.</summary>
    public static List<int> LeastBadness(TracedArray words, TracedGrid best, IReadOnlyList<string> names,
        IReadOnlyList<int> lengths, int room)
    {
        int n = lengths.Count;
        var starts = new int[n + 1]; // where the last line of the best paragraph up to j begins
        best.Set(0, 0, 0);
        for (int j = 1; j <= n; j++)
        {
            words.Pointer("line ends", j - 1);
            int choice = -1, lowest = 0;
            for (int i = j - 1; i >= 0; i--) // longer and longer last lines, until one no longer fits
            {
                int width = LineWidth(lengths, i, j);
                if (width > room)
                {
                    break;
                }
                words.Range("line", i, j - 1);
                int cost = best.Get(0, i) + Badness(width, room, j == n);
                if (choice < 0 || cost < lowest)
                {
                    (choice, lowest) = (i, cost);
                }
            }
            best.Set(0, j, lowest);
            starts[j] = choice;
            best.SetText(1, j, names[choice]);
        }
        words.Range("line", 1, 0);
        words.Pointer("line ends", -1);
        var breaks = new List<int>();
        int end = n;
        while (end > 0) // follow the choices back from the end
        {
            best.Mark(0, end, "path");
            breaks.Add(end);
            end = starts[end];
        }
        best.Mark(0, 0, "path");
        breaks.Reverse();
        return breaks;
    }

    public static int TotalBadness(IReadOnlyList<int> lengths, IReadOnlyList<int> breaks, int room)
    {
        int total = 0, start = 0;
        foreach (int end in breaks)
        {
            total += Badness(LineWidth(lengths, start, end), room, end == lengths.Count);
            start = end;
        }
        return total;
    }

    /// <summary>Set the paragraph on the page: a box for each word, and the room left over on each line shaded.</summary>
    private static void Draw(TracedPlane page, IReadOnlyList<string> names, IReadOnlyList<int> lengths,
        IReadOnlyList<int> breaks, int room)
    {
        int start = 0;
        for (int line = 0; line < breaks.Count; line++)
        {
            int end = breaks[line];
            double y = -line;
            double x = 0;
            for (int k = start; k < end; k++)
            {
                double length = lengths[k];
                page.Path($"word {k + 1}", [(x, y - 0.3), (x + length, y - 0.3), (x + length, y + 0.3), (x, y + 0.3)],
                    state: LineStates[line % 2], fill: true);
                page.Add(x + length / 2.0, y, names[k]);
                x += length + 1;
            }
            x -= 1;
            if (end < lengths.Count && x < room)
            {
                page.Path($"room {line + 1}", [(x, y - 0.3), (room, y - 0.3), (room, y + 0.3), (x, y + 0.3)],
                    state: "rejected", fill: true);
            }
            start = end;
        }
    }

    private static TracedPlane Page(Tracer t, string id, int room, int lines)
    {
        TracedPlane plane = t.Plane(id,
            JsonSerializer.SerializeToElement(new { x_min = -1, x_max = room + 1, y_min = -lines, y_max = 1 }));
        plane.Path("margin", [(room, 0.6), (room, 0.4 - lines)], state: "target");
        return plane;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("rejected", "Room left over");
        t.Legend("target", "Right margin");
        string[] names = input.GetProperty("text").GetString()!.Split(' ');
        int room = input.GetProperty("width").GetInt32();
        int[] lengths = names.Select(name => name.Length).ToArray();
        TracedArray words = t.LabelledArray("words", lengths, names);
        t.Set("width", room);

        t.Note("First fit: put each word on the current line if it fits there");
        List<int> greedy = FirstFit(words, room);
        t.Set("first fit badness", TotalBadness(lengths, greedy, room));
        Draw(Page(t, "first fit", room, greedy.Count), names, lengths, greedy, room);

        t.Note("Least badness: best[j] is the least total badness of the paragraph up to a line ending after word j");
        TracedGrid best = t.Table("best", ["badness", "line starts"], ["start", .. names]);
        List<int> chosen = LeastBadness(words, best, names, lengths, room);
        t.Set("least badness", TotalBadness(lengths, chosen, room));
        Draw(Page(t, "least badness", room, chosen.Count), names, lengths, chosen, room);
    }
}

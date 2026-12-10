// Box stacking: the tallest stack of boxes, each base strictly smaller in both directions than the one below.
//
// Every box may be used in any of its three rotations, as often as wanted. Sort the rotations by base,
// widest first, and the problem becomes a longest increasing subsequence weighted by height.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class BoxStacking
{
    private const int Height = 0, Width = 1, Depth = 2, Best = 3; // the columns of the table

    public record Rotation(int Height, int Width, int Depth, string Name);

    /// <summary>
    /// Each box three ways up, with width &lt;= depth, widest base first.
    /// The rotations of box A are called A1, A2 and A3.
    /// </summary>
    public static List<Rotation> Rotations(List<int[]> boxes)
    {
        var found = new List<Rotation>();
        for (int b = 0; b < boxes.Count; b++)
        {
            var (x, y, z) = (boxes[b][0], boxes[b][1], boxes[b][2]);
            var ways = new[] { (x, y, z), (y, x, z), (z, x, y) };
            for (int r = 0; r < 3; r++)
            {
                var (height, p, q) = ways[r];
                found.Add(new Rotation(height, Math.Min(p, q), Math.Max(p, q), $"{(char)('A' + b)}{r + 1}"));
            }
        }
        // Stable: rotations with the same base keep the order in which they were made.
        return found.OrderByDescending(r => r.Width).ThenByDescending(r => r.Depth).ToList();
    }

    /// <summary>Fill in the tallest stack with each rotation on top. Return the rows of a tallest stack, bottom first.</summary>
    public static List<int> Solve(TracedGrid table, Tracer t)
    {
        int n = table.Rows;
        int[] below = Enumerable.Repeat(-1, n).ToArray(); // the rotation under row i in its tallest stack, or -1 if it stands on the floor
        for (int i = 0; i < n; i++)
        {
            int height = table.Get(i, Height);
            int width = table.Get(i, Width);
            int depth = table.Get(i, Depth);
            int best = height; // on the floor
            for (int j = 0; j < i; j++) // only rows above have a wider base
            {
                int belowWidth = table.Get(j, Width);
                int belowDepth = table.Get(j, Depth);
                if (belowWidth > width && belowDepth > depth)
                {
                    int candidate = table.Get(j, Best) + height; // on top of the best stack ending in rotation j
                    if (candidate > best)
                    {
                        best = candidate;
                        below[i] = j;
                    }
                }
            }
            table.Set(i, Best, best);
        }

        int top = 0;
        for (int i = 1; i < n; i++)
        {
            if (table.Value(i, Best) > table.Value(top, Best))
            {
                top = i;
            }
        }
        t.Set("tallest", table.Value(top, Best));

        var stack = new List<int>();
        int k = top;
        while (k != -1)
        {
            for (int c = 0; c < 4; c++)
            {
                table.Mark(k, c, "path");
            }
            stack.Add(k);
            k = below[k];
        }
        stack.Reverse();
        return stack;
    }

    /// <summary>Draw the stack from the side: each box as a rectangle as wide as its base, centred.</summary>
    private static void Draw(TracedGrid table, List<string> names, List<int> stack, Tracer t)
    {
        int reach = table.Value(stack[0], Width) / 2 + 1; // the bottom box is the widest
        TracedPlane plane = t.Plane("stack", JsonSerializer.SerializeToElement(new
        {
            x_min = -reach, x_max = reach, y_min = 0, y_max = table.Value(stack[^1], Best),
            x_label = "width", y_label = "height",
        }));
        int floor = 0;
        foreach (int k in stack)
        {
            double half = table.Value(k, Width) / 2.0;
            int top = floor + table.Value(k, Height);
            plane.Path(names[k], [(-half, floor), (half, floor), (half, top), (-half, top)], true, "path");
            floor = top;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var boxes = input.GetProperty("boxes").EnumerateArray()
            .Select(box => box.EnumerateArray().Select(v => v.GetInt32()).ToArray()).ToList();
        List<Rotation> found = Rotations(boxes);
        var names = found.Select(r => r.Name).ToList();
        TracedGrid table = t.Grid("boxes", JsonSerializer.SerializeToElement(new
        {
            values = found.Select(r => new int?[] { r.Height, r.Width, r.Depth, null }).ToList(),
            row_labels = names,
            col_labels = new[] { "height", "width", "depth", "tallest stack" },
        }));
        List<int> stack = Solve(table, t);
        Draw(table, names, stack, t);
    }
}

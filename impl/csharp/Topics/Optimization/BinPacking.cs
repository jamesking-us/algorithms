// Bin packing: put items into as few bins of a fixed capacity as possible. Four quick rules (next fit, first
// fit, best fit, first fit decreasing) against the lower bound and the true optimum, found by exhaustive search
// on these small inputs.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class BinPacking
{
    public static readonly string[] Rules = ["next fit", "first fit", "best fit", "first fit decreasing"];

    /// <summary>The open bin the item goes into under the rule, or -1 to open a new bin. `space` is the room left in each.</summary>
    public static int ChooseBin(string rule, List<int> space, int size)
    {
        if (rule == "next fit")
        {
            int last = space.Count - 1;
            return last >= 0 && space[last] >= size ? last : -1; // only the newest bin is still open
        }
        int choice = -1;
        for (int b = 0; b < space.Count; b++)
        {
            if (space[b] >= size)
            {
                if (rule != "best fit")
                {
                    return b; // first fit: the first bin with room
                }
                if (choice == -1 || space[b] < space[choice])
                {
                    choice = b; // best fit: the bin with the least room that is still enough
                }
            }
        }
        return choice;
    }

    /// <summary>The positions of the items, largest first, ties in input order (insertion sort).</summary>
    public static int[] LargestFirst(int[] sizes)
    {
        int[] order = Enumerable.Range(0, sizes.Length).ToArray();
        for (int i = 1; i < order.Length; i++)
        {
            int k = i;
            while (k > 0 && sizes[order[k - 1]] < sizes[order[k]])
            {
                (order[k - 1], order[k]) = (order[k], order[k - 1]);
                k--;
            }
        }
        return order;
    }

    /// <summary>The sizes in the order the rule takes them: first fit decreasing sorts them first.</summary>
    public static int[] InOrder(string rule, int[] sizes) =>
        rule == "first fit decreasing" ? LargestFirst(sizes).Select(i => sizes[i]).ToArray() : (int[])sizes.Clone();

    /// <summary>Place the items in order, by the rule. Returns the number of bins. `view`, if given, draws each step.</summary>
    public static int Pack(string rule, int[] sizes, int capacity, View? view)
    {
        var space = new List<int>();
        for (int i = 0; i < sizes.Length; i++)
        {
            view?.Items!.Pointer("item", i);
            int size = view == null ? sizes[i] : view.Items!.Get(i);
            int b = ChooseBin(rule, space, size);
            if (b == -1)
            {
                space.Add(capacity);
                b = space.Count - 1;
                view?.OpenBin(b);
            }
            view?.Place(i, b, capacity - space[b], size);
            space[b] -= size;
        }
        view?.Items!.Pointer("item", -1);
        return space.Count;
    }

    /// <summary>The optimum, by trying every bin for every item, largest first, and cutting off branches that cannot win.</summary>
    public static int FewestBins(int[] sizes, int capacity)
    {
        int[] order = sizes.OrderByDescending(s => s).ToArray();
        int best = order.Length;
        var space = new List<int>();

        void PlaceRest(int i)
        {
            if (space.Count >= best)
            {
                return;
            }
            if (i == order.Length)
            {
                best = space.Count;
                return;
            }
            for (int b = 0; b < space.Count; b++)
            {
                if (space[b] >= order[i])
                {
                    space[b] -= order[i];
                    PlaceRest(i + 1);
                    space[b] += order[i];
                }
            }
            space.Add(capacity - order[i]);
            PlaceRest(i + 1);
            space.RemoveAt(space.Count - 1);
        }

        PlaceRest(0);
        return best;
    }

    /// <summary>The bins drawn on a plane: an outline per bin and a shaded box per item, with its label.</summary>
    public sealed class View(TracedPlane plane, int capacity, string[] labels)
    {
        public string[] Labels = labels;
        public TracedArray? Items;
        private int _opened;
        private readonly List<string> _placed = [];
        private readonly List<int> _points = [];

        public void OpenBin(int b)
        {
            double c = capacity;
            plane.Path($"bin {b + 1}", [(b + 0.05, 0.0), (b + 0.95, 0.0), (b + 0.95, c), (b + 0.05, c)], true);
            _opened++;
        }

        public void Place(int i, int b, int level, int size)
        {
            string name = Labels[i];
            plane.Path(name, [(b + 0.15, level + 0.1), (b + 0.85, level + 0.1), (b + 0.85, level + size - 0.1),
                (b + 0.15, level + size - 0.1)], true, "visited", true);
            _points.Add(plane.Add(b + 0.5, level + size / 2.0, $"{name} {size}"));
            _placed.Add(name);
        }

        /// <summary>Empty every bin before the next rule runs.</summary>
        public void Clear()
        {
            plane.RemoveAll(_points);
            foreach (string name in _placed)
            {
                plane.Path(name, []);
            }
            for (int b = 0; b < _opened; b++)
            {
                plane.Path($"bin {b + 1}", []);
            }
            _points.Clear();
            _placed.Clear();
            _opened = 0;
        }
    }

    /// <summary>Pack the items by each rule in turn and return the number of bins each one used.</summary>
    public static List<int> PackAll(int[] sizes, int capacity, Tracer t)
    {
        int n = sizes.Length;
        string[] labels = Enumerable.Range(0, n).Select(i => ((char)('a' + i)).ToString()).ToArray();
        int widest = Rules.Max(rule => Pack(rule, InOrder(rule, sizes), capacity, null));
        TracedPlane plane = t.Plane("bins", JsonSerializer.SerializeToElement(new
        {
            x_min = 0, x_max = widest, y_min = 0, y_max = capacity, x_label = "bin", y_label = "space used",
        }));
        TracedGrid table = t.Table("bins used", [.. Rules, "lower bound", "optimum"], ["bins"]);
        int total = sizes.Sum();
        int lower = (total + capacity - 1) / capacity;
        table.Set(4, 0, lower);
        t.Note($"Total size {total}, capacity {capacity}: no packing can use fewer than {lower} bins");
        var view = new View(plane, capacity, labels);
        view.Items = t.LabelledArray("items", sizes, labels);
        var used = new List<int>();
        foreach (string rule in Rules)
        {
            if (rule == "first fit decreasing")
            {
                int[] order = LargestFirst(sizes);
                view.Labels = order.Select(i => labels[i]).ToArray();
                view.Items = t.LabelledArray("items, largest first", order.Select(i => sizes[i]).ToArray(), view.Labels);
                t.Note("First fit decreasing: sort the items, largest first, then use first fit");
            }
            if (rule != Rules[0])
            {
                view.Clear();
            }
            t.Set("rule", rule);
            TracedArray items = view.Items;
            int count = Pack(rule, Enumerable.Range(0, n).Select(i => items.Peek(i)).ToArray(), capacity, view);
            table.Set(used.Count, 0, count);
            used.Add(count);
        }
        int best = FewestBins(sizes, capacity);
        table.Set(5, 0, best);
        for (int row = 0; row < 4; row++)
        {
            table.Mark(row, 0, used[row] == best ? "done" : "rejected");
        }
        t.Note($"Trying every placement finds {best} bins. Next fit used {used[0]}, first fit {used[1]}, best fit {used[2]}, " +
               $"first fit decreasing {used[3]}");
        return used;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Optimal");
        t.Legend("rejected", "More than optimal");
        PackAll(input.GetProperty("items").EnumerateArray().Select(v => v.GetInt32()).ToArray(),
            input.GetProperty("capacity").GetInt32(), t);
    }
}

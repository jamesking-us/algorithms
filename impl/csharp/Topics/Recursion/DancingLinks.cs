// Dancing links: Knuth's Algorithm X for exact cover, on a sparse table of doubly linked nodes.
//
// Each 1 in the table is a node linked to its neighbours left, right, up and down. Covering an item
// unlinks the options that contain it; uncovering puts the same nodes back in reverse order, which
// works because a removed node still remembers its neighbours.
using System.Text.Json;
using Algoviz;

namespace Topics.Recursion;

/// <summary>
/// Finds every set of options (rows) that together contain each item (column) exactly once.
///
/// Node 0 is the root, nodes 1..m head the item columns, and the rest are the 1s of the table.
/// The sizes table above the options shows how many options are still linked into each column.
/// </summary>
public sealed class ExactCoverSearch
{
    private readonly TracedGrid _options;
    private readonly TracedGrid _sizes;
    private readonly Tracer _t;
    private readonly IReadOnlyList<string> _names; // what each option is called
    private readonly List<int> _left = [];
    private readonly List<int> _right = [];
    private readonly List<int> _up = [];
    private readonly List<int> _down = [];
    private readonly List<int> _column = []; // the header of the node's column
    private readonly List<int> _row = []; // the option the node belongs to (-1 for the root and headers)
    private readonly int[] _size; // how many options are still linked into each column
    private readonly List<int> _chosen = []; // the options picked so far

    public List<int[]> Solutions { get; } = [];

    public ExactCoverSearch(TracedGrid options, TracedGrid sizes, Tracer t, IReadOnlyList<string> names)
    {
        _options = options;
        _sizes = sizes;
        _t = t;
        _names = names;
        int items = options.Cols;
        _size = new int[items + 1];
        for (int c = 0; c <= items; c++)
        {
            // The root and the headers form one circular row; each header starts as an empty column.
            AddNode(c, -1);
            _left[c] = c > 0 ? c - 1 : items;
            _right[c] = c < items ? c + 1 : 0;
        }
        for (int r = 0; r < options.Rows; r++)
        {
            int first = -1; // the option's first node
            for (int item = 0; item < items; item++)
            {
                if (options.Value(r, item) == 0)
                {
                    continue;
                }
                int c = item + 1;
                int node = AddNode(c, r);
                if (first < 0)
                {
                    first = node;
                }
                else
                {
                    // Append the node at the end of its option's circular row ...
                    _left[node] = _left[first];
                    _right[node] = first;
                    _right[_left[first]] = node;
                    _left[first] = node;
                }
                // ... and at the bottom of its column.
                _up[node] = _up[c];
                _down[node] = c;
                _down[_up[c]] = node;
                _up[c] = node;
                _size[c]++;
            }
        }
        for (int c = 1; c <= items; c++)
        {
            sizes.Set(0, c - 1, _size[c]);
        }
    }

    /// <summary>A new node in this column and option, linked only to itself in all four directions.</summary>
    private int AddNode(int column, int row)
    {
        int node = _left.Count;
        _left.Add(node);
        _right.Add(node);
        _up.Add(node);
        _down.Add(node);
        _column.Add(column);
        _row.Add(row);
        return node;
    }

    /// <summary>Take node j out of its column. It keeps its own up and down links.</summary>
    private void Unlink(int j)
    {
        _down[_up[j]] = _down[j];
        _up[_down[j]] = _up[j];
        int c = _column[j];
        _size[c]--;
        _options.Mark(_row[j], c - 1, "rejected");
        _sizes.Set(0, c - 1, _size[c]);
    }

    /// <summary>Put node j back where it was, using the links it kept.</summary>
    private void Relink(int j)
    {
        int c = _column[j];
        _size[c]++;
        _sizes.Set(0, c - 1, _size[c]);
        _options.Mark(_row[j], c - 1, "idle");
        _down[_up[j]] = j;
        _up[_down[j]] = j;
    }

    /// <summary>Remove column c from the header row, and every option that contains c from the other columns.</summary>
    private void Cover(int c)
    {
        _sizes.Mark(0, c - 1, "rejected");
        _right[_left[c]] = _right[c];
        _left[_right[c]] = _left[c];
        for (int i = _down[c]; i != c; i = _down[i])
        {
            _options.Mark(_row[i], c - 1, "rejected");
            for (int j = _right[i]; j != i; j = _right[j])
            {
                Unlink(j);
            }
        }
    }

    /// <summary>Undo Cover(c), visiting the nodes in exactly the opposite order.</summary>
    private void Uncover(int c)
    {
        for (int i = _up[c]; i != c; i = _up[i])
        {
            for (int j = _left[i]; j != i; j = _left[j])
            {
                Relink(j);
            }
            _options.Mark(_row[i], c - 1, "idle");
        }
        _right[_left[c]] = c;
        _left[_right[c]] = c;
        _sizes.Mark(0, c - 1, "idle");
    }

    /// <summary>Mark every cell of the option that node r belongs to.</summary>
    private void MarkOption(int r, string state)
    {
        int j = r;
        do
        {
            _options.Mark(_row[j], _column[j] - 1, state);
            j = _right[j];
        } while (j != r);
    }

    /// <summary>Algorithm X: cover the item with the fewest options left, then try each of those options in turn.</summary>
    public void Search()
    {
        _t.Enter("search", [("depth", _chosen.Count)]);
        if (_right[0] == 0)
        {
            // Every item is covered: the chosen options are an exact cover.
            int[] cover = [.. _chosen.Order()];
            Solutions.Add(cover);
            _t.Set("solutions", Solutions.Count);
            _t.Set("cover", string.Join(", ", cover.Select(r => _names[r])));
            _t.Exit();
            return;
        }
        // Choose the column with the fewest options left: the leftmost of them on a tie.
        int best = 0;
        int fewest = 0;
        for (int c = _right[0]; c != 0; c = _right[c])
        {
            int count = _sizes.Get(0, c - 1);
            if (best == 0 || count < fewest)
            {
                best = c;
                fewest = count;
            }
        }
        if (fewest == 0)
        {
            // No option left contains this item, so nothing below here can cover it.
            _sizes.Mark(0, best - 1, "active");
            _sizes.Mark(0, best - 1, "idle");
            _t.Exit();
            return;
        }
        Cover(best);
        for (int r = _down[best]; r != best; r = _down[r])
        {
            _chosen.Add(_row[r]);
            MarkOption(r, "path");
            for (int j = _right[r]; j != r; j = _right[j])
            {
                Cover(_column[j]);
            }
            Search();
            for (int j = _left[r]; j != r; j = _left[j])
            {
                Uncover(_column[j]);
            }
            MarkOption(r, "rejected"); // still out of play while column best is covered
            _chosen.RemoveAt(_chosen.Count - 1);
        }
        Uncover(best);
        _t.Exit();
    }
}

public static class DancingLinks
{
    /// <summary>Return every exact cover of the options table, each as a sorted array of row numbers.</summary>
    public static List<int[]> ExactCovers(Tracer t, TracedGrid options, TracedGrid sizes, IReadOnlyList<string> names)
    {
        var links = new ExactCoverSearch(options, sizes, t, names);
        links.Search();
        if (links.Solutions.Count == 0)
        {
            t.Note("Every branch ended at an item that no option left could cover: there is no exact cover");
        }
        return links.Solutions;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        JsonElement spec = input.GetProperty("options");
        List<string> items = spec.GetProperty("col_labels").EnumerateArray().Select(label => label.GetString()!).ToList();
        List<string> names = spec.GetProperty("row_labels").EnumerateArray().Select(label => label.GetString()!).ToList();
        TracedGrid sizes = t.Table("sizes", ["size"], items);
        TracedGrid options = t.Grid("options", spec);
        t.Legend("path", "Chosen");
        t.Legend("rejected", "Covered");
        t.Legend("active", "No option left");
        ExactCovers(t, options, sizes, names);
    }
}

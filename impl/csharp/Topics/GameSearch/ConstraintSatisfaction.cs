// Constraint satisfaction: colour a map by backtracking, pruning with forward checking or AC-3.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

/// <summary>Give every region one of the colours so that no two regions that share a border match.</summary>
public sealed class ConstraintSatisfaction
{
    private readonly Tracer _t;
    private readonly TracedGraph _borders;
    private readonly int _colours; // how many colours there are; on screen they are numbered from 1
    private readonly bool _mrv; // choose the region with the fewest colours left, not the first uncoloured one
    private readonly bool _ac3; // after each choice run AC-3, not just forward checking
    private readonly List<int>[] _neighbours;
    private readonly int[] _colour; // the colour given to each region, or -1
    // _allowed[region, c]: can the region still take colour c, given the regions coloured so far?
    private readonly bool[,] _allowed;
    private readonly TracedGrid _domains;
    private int _backtracks; // how many choices have been undone

    public ConstraintSatisfaction(TracedGraph borders, int colours, bool mrv, bool ac3, Tracer t)
    {
        _t = t;
        _borders = borders;
        _colours = colours;
        _mrv = mrv;
        _ac3 = ac3;
        int regions = borders.Size;
        _neighbours = new List<int>[regions];
        for (int region = 0; region < regions; region++)
        {
            _neighbours[region] = [];
        }
        foreach (var (u, v, _) in borders.Edges)
        {
            _neighbours[u].Add(v);
            _neighbours[v].Add(u);
        }
        _colour = new int[regions];
        Array.Fill(_colour, -1);
        _allowed = new bool[regions, colours];
        var names = new List<string>();
        for (int region = 0; region < regions; region++)
        {
            names.Add(borders.Label(region));
            for (int c = 0; c < colours; c++)
            {
                _allowed[region, c] = true;
            }
        }
        var numbers = new List<string>();
        for (int c = 0; c < colours; c++)
        {
            numbers.Add((c + 1).ToString());
        }
        _domains = t.Table("domains", names, numbers);
        t.Set("backtracks", 0);
    }

    /// <summary>Return the colour of every region, or an empty array if the map cannot be coloured.</summary>
    public int[] Solve()
    {
        if (Assign())
        {
            _t.Note("Every region has a colour, and no border has the same colour on both sides");
            return (int[])_colour.Clone();
        }
        _t.Note($"Every choice has been tried: {_colours} colours are not enough for this map");
        return [];
    }

    /// <summary>Colour one more region and then all the others. Return false if that cannot be done.</summary>
    private bool Assign()
    {
        int region = Choose();
        if (region == -1)
        {
            return true; // every region has its colour
        }
        _t.Enter("assign", [("region", _borders.Label(region))]);
        _borders.MarkNode(region, "active");
        for (int c = 0; c < _colours; c++)
        {
            if (!_allowed[region, c])
            {
                continue;
            }
            _colour[region] = c;
            _domains.Mark(region, c, "done");
            _borders.SetValue(region, c + 1);
            _borders.MarkNode(region, "done");
            var removed = new List<(int Region, int Colour)>(); // the (region, colour) pairs this choice rules out
            if (Propagate(region, removed) && Assign())
            {
                _t.Exit();
                return true;
            }
            // Backtrack: give back what the choice ruled out, and rule the choice itself out.
            for (int k = removed.Count - 1; k >= 0; k--)
            {
                _allowed[removed[k].Region, removed[k].Colour] = true;
                _domains.Mark(removed[k].Region, removed[k].Colour, "idle");
            }
            _colour[region] = -1;
            _domains.Mark(region, c, "rejected");
            _borders.SetValue(region, null);
            _borders.MarkNode(region, "active");
            _backtracks++;
            _t.Set("backtracks", _backtracks);
        }
        for (int c = 0; c < _colours; c++)
        {
            if (_allowed[region, c])
            {
                _domains.Mark(region, c, "idle"); // the row is exhausted: wipe it before going back up
            }
        }
        _borders.MarkNode(region, "idle");
        _t.Exit();
        return false;
    }

    /// <summary>The next region to colour, or -1 if none is left.</summary>
    private int Choose()
    {
        int best = -1;
        for (int region = 0; region < _colour.Length; region++)
        {
            if (_colour[region] != -1)
            {
                continue;
            }
            if (best == -1 || (_mrv && Count(region) < Count(best)))
            {
                best = region;
            }
        }
        return best;
    }

    /// <summary>How many colours the region can still take.</summary>
    private int Count(int region)
    {
        int total = 0;
        for (int c = 0; c < _colours; c++)
        {
            if (_allowed[region, c])
            {
                total++;
            }
        }
        return total;
    }

    /// <summary>Rule out what the region's new colour makes impossible. False if some region is left with no colour.</summary>
    private bool Propagate(int region, List<(int Region, int Colour)> removed) =>
        _ac3 ? ArcConsistency(region, removed) : ForwardCheck(region, removed);

    /// <summary>Take the region's colour away from its uncoloured neighbours.</summary>
    private bool ForwardCheck(int region, List<(int Region, int Colour)> removed)
    {
        int c = _colour[region];
        foreach (int other in _neighbours[region])
        {
            if (_colour[other] != -1 || !_allowed[other, c])
            {
                continue;
            }
            _borders.Inspect(region, other);
            if (!Remove(other, c, removed))
            {
                return false;
            }
        }
        return true;
    }

    /// <summary>AC-3: keep taking away colours that a neighbour's only remaining colour rules out.</summary>
    private bool ArcConsistency(int region, List<(int Region, int Colour)> removed)
    {
        // An arc (x, y) waits to be checked: does every colour of x leave y something to take?
        var queue = new Queue<(int X, int Y)>();
        foreach (int other in _neighbours[region])
        {
            if (_colour[other] == -1)
            {
                queue.Enqueue((other, region));
            }
        }
        while (queue.Count > 0)
        {
            var (x, y) = queue.Dequeue();
            int c = OnlyColour(y);
            if (c == -1 || !_allowed[x, c])
            {
                continue; // y has a choice, or x cannot be c anyway: the arc is consistent
            }
            _borders.Inspect(y, x);
            if (!Remove(x, c, removed))
            {
                return false;
            }
            if (Count(x) == 1)
            {
                int last = OnlyColour(x) + 1;
                _t.Note($"{_borders.Label(x)} can only take colour {last} now: its other neighbours must check again");
            }
            foreach (int z in _neighbours[x])
            {
                if (z != y && _colour[z] == -1)
                {
                    queue.Enqueue((z, x)); // x has fewer colours now: its other neighbours must look again
                }
            }
        }
        return true;
    }

    /// <summary>The one colour the region can have, or -1 if it still has a choice.</summary>
    private int OnlyColour(int region)
    {
        if (_colour[region] != -1)
        {
            return _colour[region];
        }
        if (Count(region) != 1)
        {
            return -1;
        }
        int c = 0;
        while (!_allowed[region, c])
        {
            c++;
        }
        return c;
    }

    /// <summary>Rule colour c out for a region. Return false if that leaves it with no colour at all.</summary>
    private bool Remove(int region, int c, List<(int Region, int Colour)> removed)
    {
        _allowed[region, c] = false;
        _domains.Mark(region, c, "rejected");
        removed.Add((region, c));
        if (Count(region) > 0)
        {
            return true;
        }
        _t.Note($"{_borders.Label(region)} has no colour left: this choice cannot be completed");
        return false;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGraph borders = t.Graph("map", input.GetProperty("map"));
        var problem = new ConstraintSatisfaction(
            borders, input.GetProperty("colours").GetInt32(), input.GetProperty("mrv").GetBoolean(),
            input.GetProperty("ac3").GetBoolean(), t);
        problem.Solve();
    }
}

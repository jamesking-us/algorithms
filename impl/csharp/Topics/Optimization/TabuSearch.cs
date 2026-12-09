// Tabu search for maximum cut: always take the best move, even a bad one, but do not undo a recent move.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public sealed class TabuSearch
{
    private static readonly string[] Sides = ["visited", "target"]; // how each side of the cut is coloured
    private const int Gain = 0; // the table's columns
    private const int Tabu = 1;

    private readonly TracedGraph _graph;
    private readonly TracedGrid _moves; // one row per node: what moving it would gain, and until when it may not move
    private readonly TracedPlot _chart;
    private readonly Tracer _t;
    private readonly int[] _tabuUntil; // node v may not move again before iteration _tabuUntil[v] + 1

    public int[] Side { get; }
    public int Cut { get; private set; }
    public int Best { get; private set; }
    public int[] BestSide { get; private set; }

    public TabuSearch(TracedGraph graph, TracedGrid moves, TracedPlot chart, Tracer t, int[] side)
    {
        _graph = graph;
        _moves = moves;
        _chart = chart;
        _t = t;
        Side = (int[])side.Clone();
        _tabuUntil = new int[graph.Size];
        Cut = CutWeight(graph, Side);
        Best = Cut;
        BestSide = (int[])Side.Clone();
    }

    /// <summary>The total weight of the edges whose ends are on different sides.</summary>
    public static int CutWeight(TracedGraph graph, int[] side)
    {
        int total = 0;
        foreach ((int u, int v, double w) in graph.Edges)
        {
            if (side[u] != side[v])
            {
                total += (int)w;
            }
        }
        return total;
    }

    /// <summary>How much the cut would grow if v changed sides: its uncut edges join the cut and its cut edges leave.</summary>
    public static int GainOf(TracedGraph graph, int[] side, int v)
    {
        int gain = 0;
        foreach ((int a, int b, double w) in graph.Edges)
        {
            if (a == v || b == v)
            {
                int other = a == v ? b : a;
                gain += side[other] == side[v] ? (int)w : -(int)w;
            }
        }
        return gain;
    }

    /// <summary>The move with the largest gain that is not tabu, or that is tabu but would beat the best cut so far.</summary>
    private int Choose(int iteration)
    {
        int chosen = -1;
        int chosenGain = 0;
        for (int v = 0; v < _graph.Size; v++)
        {
            int gain = _moves.Get(v, Gain);
            bool tabu = iteration <= _tabuUntil[v];
            // Aspiration: a tabu move is allowed after all if it leads somewhere never reached before.
            bool allowed = !tabu || Cut + gain > Best;
            if (allowed && (chosen < 0 || gain > chosenGain))
            {
                chosen = v;
                chosenGain = gain;
            }
        }
        return chosen;
    }

    /// <summary>Move v to the other side, update the gains it changes and make moving it back tabu.</summary>
    private void Flip(int v, int iteration, int tenure)
    {
        Cut += _moves.Value(v, Gain);
        Side[v] = 1 - Side[v];
        _graph.MarkNode(v, Sides[Side[v]]);
        _moves.Set(v, Gain, -_moves.Value(v, Gain));
        foreach (int u in _graph.Neighbors(v))
        {
            int w = (int)_graph.Weight(v, u);
            // The edge u-v has just joined the cut or left it, and the gain of moving u changes by twice its weight.
            if (Side[u] == Side[v])
            {
                _graph.MarkEdge(v, u, "idle");
                _moves.Set(u, Gain, _moves.Value(u, Gain) + 2 * w);
            }
            else
            {
                _graph.MarkEdge(v, u, "done");
                _moves.Set(u, Gain, _moves.Value(u, Gain) - 2 * w);
            }
        }
        if (tenure > 0)
        {
            _tabuUntil[v] = iteration + tenure;
            _moves.Set(v, Tabu, _tabuUntil[v]);
            _moves.Mark(v, Tabu, "rejected");
        }
    }

    /// <summary>Make <paramref name="iterations"/> moves and return the sides of the best cut seen.</summary>
    public int[] Search(int iterations, int tenure)
    {
        _chart.Add("cut", 0, Cut);
        _chart.Add("best", 0, Best);
        for (int iteration = 1; iteration <= iterations; iteration++)
        {
            _t.Set("iteration", iteration);
            int v = Choose(iteration);
            if (v < 0)
            {
                _t.Note("Every node is tabu: no move is allowed this time");
            }
            else
            {
                if (iteration <= _tabuUntil[v])
                {
                    _t.Note($"Moving {_graph.Label(v)} is tabu, but it beats the best cut so far: aspiration allows it");
                }
                else if (_moves.Value(v, Gain) < 0)
                {
                    _t.Note($"No move improves the cut. Take the least bad one: move {_graph.Label(v)}");
                }
                Flip(v, iteration, tenure);
                _t.Set("cut", Cut);
            }
            // Moves made `tenure` iterations ago stop being tabu.
            for (int u = 0; u < _graph.Size; u++)
            {
                if (_tabuUntil[u] == iteration)
                {
                    _moves.Clear(u, Tabu);
                    _moves.Mark(u, Tabu, "idle");
                }
            }
            if (Cut > Best)
            {
                Best = Cut;
                BestSide = (int[])Side.Clone();
                _t.Set("best", Best);
            }
            _chart.Add("cut", iteration, Cut);
            _chart.Add("best", iteration, Best);
        }
        return BestSide;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGraph graph = t.Graph("graph", input.GetProperty("graph"));
        t.Legend("visited", "Side 1");
        t.Legend("target", "Side 2");
        t.Legend("done", "In the cut");
        t.Legend("rejected", "Tabu");
        int n = graph.Size;
        int[] side = input.GetProperty("start").EnumerateArray().Select(s => s.GetInt32()).ToArray();
        for (int v = 0; v < n; v++)
        {
            graph.MarkNode(v, Sides[side[v]]);
        }
        foreach ((int u, int v, double _) in graph.Edges)
        {
            if (side[u] != side[v])
            {
                graph.MarkEdge(u, v, "done");
            }
        }
        TracedGrid moves = t.Table("moves", Enumerable.Range(0, n).Select(graph.Label).ToList(), ["gain", "tabu until"]);
        for (int v = 0; v < n; v++)
        {
            moves.Set(v, Gain, GainOf(graph, side, v));
        }
        TracedPlot chart = t.Plot("cut weight", ["cut", "best"], "iteration", "weight");
        var search = new TabuSearch(graph, moves, chart, t, side);
        t.Set("cut", search.Cut);
        t.Set("best", search.Best);
        int[] bestSide = search.Search(input.GetProperty("iterations").GetInt32(), input.GetProperty("tenure").GetInt32());

        if (search.Cut < search.Best)
        {
            t.Note("Return to the best cut seen");
            for (int v = 0; v < n; v++)
            {
                if (bestSide[v] != search.Side[v])
                {
                    graph.MarkNode(v, Sides[bestSide[v]]);
                }
            }
            foreach ((int u, int v, double _) in graph.Edges)
            {
                bool wasCut = bestSide[u] != bestSide[v];
                if (wasCut != (search.Side[u] != search.Side[v]))
                {
                    graph.MarkEdge(u, v, wasCut ? "done" : "idle");
                }
            }
        }
        t.Set("cut", search.Best);
    }
}

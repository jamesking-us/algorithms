// DFA minimisation by Moore's partition refinement: split the states into blocks until no letter can tell two states of a block apart.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

/// <summary>A complete DFA: from every state, one transition on every letter. State 0 is the start.</summary>
public sealed class DfaMinimisation
{
    /// <summary>The letters of each arrow, in the order the arrows first appear.</summary>
    private sealed class Arrows : List<(int U, int V, string Letters)>
    {
        public void AddLetter(int u, int v, char letter)
        {
            int k = FindIndex(a => a.U == u && a.V == v);
            if (k >= 0) this[k] = (u, v, this[k].Letters + letter);
            else Add((u, v, letter.ToString()));
        }
    }

    /// <summary>
    /// A directed graph in the standard shape. Arrows from a state to itself go in its label instead,
    /// since the drawing cannot show them.
    /// </summary>
    private static JsonElement Drawing(List<string> labels, List<(double X, double Y)> places, Arrows arrows)
    {
        var nodes = new List<object>();
        for (int s = 0; s < labels.Count; s++)
        {
            string loop = arrows.Where(a => a.U == s && a.V == s).Select(a => a.Letters).FirstOrDefault() ?? "";
            string label = labels[s] + (loop.Length > 0 ? " ↺" + loop : "");
            nodes.Add(new { label, x = places[s].X, y = places[s].Y });
        }
        var edges = arrows.Where(a => a.U != a.V).Select(a => new[] { a.U, a.V }).ToList();
        return JsonSerializer.SerializeToElement(new { directed = true, nodes, edges });
    }

    private static void LabelArrows(TracedGraph graph, Arrows arrows)
    {
        foreach (var (u, v, letters) in arrows)
        {
            if (u != v) graph.LabelEdge(u, v, string.Join(",", letters.ToCharArray()));
        }
    }

    private readonly Tracer _t;
    private readonly List<(double X, double Y)> _places;
    private readonly bool[] _accepting;
    private readonly char[] _alphabet;
    private readonly int[][] _delta; // _delta[s][c]: where letter c leads from s
    private readonly TracedGraph _graph;
    private readonly TracedGrid _table;
    private List<int> _reachable = [];

    public DfaMinimisation(JsonElement input, Tracer t)
    {
        _t = t;
        _places = [.. input.GetProperty("nodes").EnumerateArray().Select(p => (p[0].GetDouble(), p[1].GetDouble()))];
        int n = _places.Count;
        _accepting = new bool[n];
        foreach (JsonElement s in input.GetProperty("accept").EnumerateArray()) _accepting[s.GetInt32()] = true;
        var edges = input.GetProperty("edges").EnumerateArray()
            .Select(e => (U: e[0].GetInt32(), V: e[1].GetInt32(), Letters: e[2].GetString()!)).ToList();
        _alphabet = [.. edges.SelectMany(e => e.Letters).Distinct().Order()];
        _delta = new int[n][];
        for (int s = 0; s < n; s++) _delta[s] = new int[_alphabet.Length];
        var arrows = new Arrows();
        foreach (var (u, v, letters) in edges)
        {
            foreach (char letter in letters)
            {
                arrows.AddLetter(u, v, letter);
                _delta[u][Array.IndexOf(_alphabet, letter)] = v;
            }
        }
        List<string> labels = [.. Enumerable.Range(0, n).Select(s => s.ToString())];
        _graph = t.Graph("dfa", Drawing(labels, _places, arrows));
        LabelArrows(_graph, arrows);
        for (int s = 0; s < n; s++)
        {
            if (_accepting[s]) _graph.MarkNode(s, "target");
        }
        _table = t.Table("blocks", labels, ["block", .. _alphabet.Select(c => c.ToString())]);
    }

    /// <summary>Only states that some input can reach matter: walk the transitions from the start.</summary>
    public void FindReachable()
    {
        int n = _delta.Length;
        var seen = new bool[n];
        seen[0] = true;
        _reachable = [0];
        for (int head = 0; head < _reachable.Count; head++)
        {
            int s = _reachable[head];
            for (int c = 0; c < _alphabet.Length; c++)
            {
                int v = _delta[s][c];
                _graph.Inspect(s, v);
                if (!seen[v])
                {
                    seen[v] = true;
                    _reachable.Add(v);
                }
            }
        }
        _reachable.Sort();
        for (int s = 0; s < n; s++)
        {
            if (!seen[s]) _graph.MarkNode(s, "rejected");
        }
    }

    /// <summary>Moore's algorithm. Returns the number of blocks in the final partition.</summary>
    public int Refine()
    {
        // Round 0: accepting states and the rest. Blocks are numbered in order of their first state.
        var number = new Dictionary<string, int>();
        foreach (int s in _reachable)
        {
            string key = _accepting[s] ? "1" : "0";
            if (!number.TryGetValue(key, out int block))
            {
                block = number.Count;
                number[key] = block;
            }
            _table.Set(s, 0, block);
            _graph.SetValue(s, block);
        }
        int count = number.Count;
        _t.Set("blocks", count);
        int rounds = 0;
        while (true)
        {
            rounds++;
            _t.Set("round", rounds);
            // Where does each letter lead, block by block?
            foreach (int s in _reachable)
            {
                for (int c = 0; c < _alphabet.Length; c++)
                {
                    int v = _delta[s][c];
                    _graph.Inspect(s, v);
                    int block = _table.Get(v, 0);
                    _table.Set(s, 1 + c, block);
                }
            }
            // States stay together only if they agree on their own block and on every letter's.
            number.Clear();
            foreach (int s in _reachable)
            {
                var signature = new List<int>();
                for (int col = 0; col < 1 + _alphabet.Length; col++)
                {
                    signature.Add(_table.Get(s, col));
                }
                string key = string.Join(",", signature);
                if (!number.TryGetValue(key, out int block))
                {
                    block = number.Count;
                    number[key] = block;
                }
                _table.Set(s, 0, block);
                _graph.SetValue(s, block);
            }
            if (number.Count == count)
            {
                _t.Note($"Round {rounds} split no block: the {count} blocks are final");
                return count;
            }
            _t.Note($"Round {rounds} split {count} blocks into {number.Count}");
            count = number.Count;
            _t.Set("blocks", count);
        }
    }

    /// <summary>One state per block, placed where its first state is, with the transitions of that state.</summary>
    public void BuildMinimal(int count)
    {
        var first = new int[count];
        Array.Fill(first, -1);
        var members = new string[count];
        Array.Fill(members, "");
        foreach (int s in _reachable)
        {
            int block = _table.Value(s, 0);
            members[block] += (members[block].Length > 0 ? "," : "") + s;
            if (first[block] < 0) first[block] = s;
        }
        var arrows = new Arrows();
        for (int block = 0; block < count; block++)
        {
            for (int c = 0; c < _alphabet.Length; c++)
            {
                int target = _table.Value(_delta[first[block]][c], 0);
                arrows.AddLetter(block, target, _alphabet[c]);
            }
        }
        TracedGraph minimal = _t.Graph("minimal", Drawing([.. members], [.. first.Select(s => _places[s])], arrows));
        LabelArrows(minimal, arrows);
        for (int block = 0; block < count; block++)
        {
            if (_accepting[first[block]]) minimal.MarkNode(block, "target");
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "Accepting");
        t.Legend("rejected", "Unreachable");
        var minimiser = new DfaMinimisation(input, t);
        minimiser.FindReachable();
        int count = minimiser.Refine();
        minimiser.BuildMinimal(count);
    }
}

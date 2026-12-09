// Subset construction: turn an NFA into a DFA whose states are the sets of states the NFA can be in.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

/// <summary>
/// The NFA is a graph whose edges carry letters, or nothing (ε). The DFA is built as linked nodes.
/// Every DFA state stands for a set of NFA states, closed under ε-transitions. Its transition
/// on a letter leads to the set the NFA can reach by reading that letter from any of them.
/// </summary>
public sealed class SubsetConstruction
{
    private static string SetName(List<int> states) => "{" + string.Join(",", states) + "}";

    /// <summary>A, B, C, ... for the DFA's states, in the order they are found.</summary>
    private static string StateName(int k) => k < 26 ? ((char)('A' + k)).ToString() : $"S{k}";

    private readonly Tracer _t;
    private readonly int _start;
    private readonly bool[] _accepting;
    private readonly List<(int To, string Letters)>[] _arrows; // the arrows out of each state; no letters means ε
    private readonly char[] _alphabet;
    private readonly TracedGraph _nfa;
    private readonly TracedNodes _dfa;
    private readonly List<List<int>> _sets = []; // the NFA states of each DFA state
    private readonly Dictionary<string, int> _found = []; // a set's name to its DFA state
    private readonly List<TracedNode> _states = [];
    private readonly List<string> _loops = []; // the letters on which each DFA state stays where it is

    public SubsetConstruction(JsonElement input, Tracer t)
    {
        _t = t;
        var positions = input.GetProperty("nodes").EnumerateArray().ToList();
        int n = positions.Count;
        _start = input.GetProperty("start").GetInt32();
        _accepting = new bool[n];
        foreach (JsonElement s in input.GetProperty("accept").EnumerateArray()) _accepting[s.GetInt32()] = true;
        // The arrows out of each state, in input order.
        _arrows = new List<(int, string)>[n];
        for (int s = 0; s < n; s++) _arrows[s] = [];
        var loops = new string[n];
        Array.Fill(loops, "");
        var edges = input.GetProperty("edges").EnumerateArray()
            .Select(e => (U: e[0].GetInt32(), V: e[1].GetInt32(), Letters: e[2].GetString()!)).ToList();
        var seen = new SortedSet<char>();
        foreach (var (u, v, letters) in edges)
        {
            _arrows[u].Add((v, letters));
            if (u == v) loops[u] += letters.Length == 0 ? "ε" : letters;
            seen.UnionWith(letters);
        }
        _alphabet = [.. seen];

        // The drawing cannot show an arrow from a state to itself, so a loop's letters go in the label.
        var nodes = new List<object>();
        for (int s = 0; s < n; s++)
        {
            string label = s.ToString() + (loops[s].Length > 0 ? " ↺" + loops[s] : "");
            nodes.Add(new { label, x = positions[s][0].GetDouble(), y = positions[s][1].GetDouble() });
        }
        var arrows = edges.Where(e => e.U != e.V).Select(e => new[] { e.U, e.V }).ToList();
        _nfa = t.Graph("nfa", JsonSerializer.SerializeToElement(new { directed = true, nodes, edges = arrows }));
        foreach (var (u, v, letters) in edges)
        {
            if (u != v)
            {
                _nfa.LabelEdge(u, v, letters.Length > 0 ? string.Join(",", letters.ToCharArray()) : "ε");
            }
        }
        for (int s = 0; s < n; s++)
        {
            if (_accepting[s]) _nfa.MarkNode(s, "target");
        }
        _dfa = t.Nodes("dfa", "tree");
    }

    /// <summary>How an NFA state is drawn when it is not in play: accepting states stay marked.</summary>
    private string Rest(int s) => _accepting[s] ? "target" : "idle";

    /// <summary>The NFA states one arrow labelled <paramref name="letter"/> away from any of <paramref name="states"/>.</summary>
    private List<int> Move(List<int> states, char letter)
    {
        var reached = new List<int>();
        foreach (int s in states)
        {
            foreach (var (to, letters) in _arrows[s])
            {
                if (letters.Contains(letter))
                {
                    _nfa.Inspect(s, to);
                    if (!reached.Contains(to))
                    {
                        reached.Add(to);
                        _nfa.MarkNode(to, "frontier");
                    }
                }
            }
        }
        return reached;
    }

    /// <summary>The states and every NFA state reachable from them along ε-arrows alone, in increasing order.</summary>
    private List<int> Closure(List<int> states)
    {
        var inside = new bool[_arrows.Length];
        foreach (int s in states) inside[s] = true;
        var stack = new List<int>(states);
        while (stack.Count > 0)
        {
            int s = stack[^1];
            stack.RemoveAt(stack.Count - 1);
            foreach (var (to, letters) in _arrows[s])
            {
                if (letters.Length == 0)
                {
                    _nfa.Inspect(s, to);
                    if (!inside[to])
                    {
                        inside[to] = true;
                        _nfa.MarkNode(to, "frontier");
                        stack.Add(to);
                    }
                }
            }
        }
        return [.. Enumerable.Range(0, inside.Length).Where(s => inside[s])];
    }

    /// <summary>The DFA state for a set of NFA states, made if the set has not been seen before.</summary>
    private int StateFor(List<int> states)
    {
        string name = SetName(states);
        if (_found.TryGetValue(name, out int known)) return known;
        int k = _sets.Count;
        _sets.Add(states);
        _found[name] = k;
        _states.Add(_dfa.Create(k, StateName(k)));
        _loops.Add("");
        _t.Set(StateName(k), name);
        _states[k].Mark("frontier");
        return k;
    }

    public void Build()
    {
        _nfa.MarkNode(_start, "frontier");
        StateFor(Closure([_start]));
        foreach (int s in _sets[0]) _nfa.MarkNode(s, Rest(s));
        // The states not yet processed are those from k on, in the order found.
        for (int k = 0; k < _sets.Count; k++)
        {
            List<int> current = _sets[k];
            _states[k].Mark("active");
            foreach (int s in current) _nfa.MarkNode(s, "active");
            foreach (char letter in _alphabet)
            {
                _t.Set("letter", letter.ToString());
                List<int> reached = Closure(Move(current, letter));
                if (reached.Count > 0) // no arrow at all is left out, rather than leading to an empty set
                {
                    int target = StateFor(reached);
                    if (target == k)
                    {
                        _loops[k] += letter;
                        _states[k].Note("↺" + _loops[k]);
                    }
                    else
                    {
                        _states[k].SetChild(letter.ToString(), _states[target]);
                    }
                }
                foreach (int s in reached)
                {
                    _nfa.MarkNode(s, current.Contains(s) ? "active" : Rest(s));
                }
            }
            foreach (int s in current) _nfa.MarkNode(s, Rest(s));
            _states[k].Mark("done");
        }
        _t.Set("letter", null);
        for (int k = 0; k < _sets.Count; k++)
        {
            if (_sets[k].Any(s => _accepting[s]))
            {
                _states[k].Mark("target");
            }
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "Accepting");
        t.Legend("done", "Processed");
        new SubsetConstruction(input, t).Build();
    }
}

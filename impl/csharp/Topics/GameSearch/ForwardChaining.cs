// Forward and backward chaining: derive a goal from facts and if-then rules, from the facts up or from the goal down.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

public static class ForwardChaining
{
    /// <summary>
    /// Horn rules "if all of these, then that" over named symbols, drawn as an AND-OR graph.
    /// Symbols are the first nodes, then one node per rule. Every premise has an arrow into its
    /// rule, and every rule an arrow to its conclusion.
    /// </summary>
    public sealed class Rules
    {
        public List<string> Names { get; }
        public List<int[]> Premises { get; }
        public List<int> Conclusion { get; }
        public List<int> Facts { get; }
        public bool[] IsFact { get; }
        public int Goal { get; }

        public Rules(JsonElement input)
        {
            Names = [.. input.GetProperty("symbols").EnumerateArray().Select(s => s.GetProperty("label").GetString()!)];
            Premises = [.. input.GetProperty("rules").EnumerateArray()
                .Select(rule => rule.GetProperty("if").EnumerateArray().Select(name => Names.IndexOf(name.GetString()!)).ToArray())];
            Conclusion = [.. input.GetProperty("rules").EnumerateArray()
                .Select(rule => Names.IndexOf(rule.GetProperty("then").GetString()!))];
            Facts = [.. input.GetProperty("facts").EnumerateArray().Select(name => Names.IndexOf(name.GetString()!))];
            IsFact = new bool[Names.Count];
            foreach (int fact in Facts)
            {
                IsFact[fact] = true;
            }
            Goal = Names.IndexOf(input.GetProperty("goal").GetString()!);
        }

        /// <summary>The graph node of a rule.</summary>
        public int Node(int rule) => Names.Count + rule;

        public JsonElement Drawing(JsonElement input)
        {
            var nodes = new List<object>();
            var edges = new List<int[]>();
            foreach (JsonElement s in input.GetProperty("symbols").EnumerateArray())
            {
                nodes.Add(new { label = s.GetProperty("label").GetString(), x = s.GetProperty("x").GetDouble(), y = s.GetProperty("y").GetDouble() });
            }
            int r = 0;
            foreach (JsonElement rule in input.GetProperty("rules").EnumerateArray())
            {
                nodes.Add(new { label = $"r{r + 1}", x = rule.GetProperty("x").GetDouble(), y = rule.GetProperty("y").GetDouble() });
                foreach (int p in Premises[r])
                {
                    edges.Add([p, Node(r)]);
                }
                edges.Add([Node(r), Conclusion[r]]);
                r++;
            }
            return JsonSerializer.SerializeToElement(new { directed = true, nodes, edges });
        }

        /// <summary>Mark the rules that derived a symbol, all the way down to the facts.</summary>
        public void ShowProof(TracedGraph graph, int symbol, int[] used)
        {
            graph.MarkNode(symbol, "path");
            int r = used[symbol];
            if (r == -1)
            {
                return; // a fact
            }
            graph.MarkEdge(Node(r), symbol, "path");
            graph.MarkNode(Node(r), "path");
            foreach (int p in Premises[r])
            {
                graph.MarkEdge(p, Node(r), "path");
                ShowProof(graph, p, used);
            }
        }
    }

    /// <summary>
    /// Fire every rule whose premises are all known, until the goal is derived or nothing new follows.
    /// Each rule keeps a count of its premises not yet known; the agenda holds symbols known to be
    /// true but not yet used.
    /// </summary>
    public static bool Forward(Rules rules, TracedGraph graph, Tracer t)
    {
        int[] count = [.. rules.Premises.Select(p => p.Length)];
        for (int r = 0; r < count.Length; r++)
        {
            graph.SetValue(rules.Node(r), count[r]);
        }
        var known = new bool[rules.Names.Count];
        int[] used = [.. Enumerable.Repeat(-1, rules.Names.Count)]; // the rule that first derived each symbol
        TracedQueue agenda = t.Queue("agenda", of: "rules");
        foreach (int fact in rules.Facts)
        {
            agenda.Push(fact);
            graph.MarkNode(fact, "frontier");
        }
        while (agenda.Count > 0)
        {
            int p = agenda.Pop();
            if (p == rules.Goal)
            {
                known[p] = true;
                t.Note($"{rules.Names[p]} is on the agenda: the goal follows from the facts");
                rules.ShowProof(graph, p, used);
                return true;
            }
            if (known[p])
            {
                continue;
            }
            known[p] = true;
            graph.MarkNode(p, "done");
            foreach (int ruleNode in graph.Neighbors(p))
            {
                int r = ruleNode - rules.Names.Count;
                count[r]--;
                graph.SetValue(ruleNode, count[r]);
                if (count[r] == 0)
                {
                    // Every premise is known: the rule fires and its conclusion joins the agenda.
                    int q = rules.Conclusion[r];
                    graph.MarkNode(ruleNode, "done");
                    graph.MarkEdge(ruleNode, q, "done");
                    if (used[q] == -1 && !rules.IsFact[q])
                    {
                        used[q] = r;
                    }
                    agenda.Push(q);
                    graph.MarkNode(q, "frontier");
                }
            }
        }
        t.Note($"The agenda is empty and {rules.Names[rules.Goal]} was never derived: it does not follow");
        return false;
    }

    /// <summary>
    /// Work down from the goal: a symbol holds if it is a fact, or if some rule concludes it and
    /// every premise of that rule holds. A symbol already being proved further up is not tried again.
    /// </summary>
    public sealed class BackwardChaining
    {
        private readonly Rules _rules;
        private readonly TracedGraph _graph;
        private readonly Tracer _t;
        private readonly bool[] _known;
        private readonly bool[] _open; // symbols on the stack of goals
        private readonly TracedStack _goals;

        public int[] Used { get; } // the rule that proved each symbol

        public BackwardChaining(Rules rules, TracedGraph graph, Tracer t)
        {
            _rules = rules;
            _graph = graph;
            _t = t;
            _known = new bool[rules.Names.Count];
            Used = [.. Enumerable.Repeat(-1, rules.Names.Count)];
            _open = new bool[rules.Names.Count];
            _goals = t.Stack("goals", of: "rules");
            foreach (int fact in rules.Facts)
            {
                _known[fact] = true;
                graph.MarkNode(fact, "done");
            }
        }

        public bool Prove(int q)
        {
            if (_known[q])
            {
                return true;
            }
            if (_open[q])
            {
                _t.Note($"{_rules.Names[q]} is already being proved further up: going round a loop proves nothing");
                return false;
            }
            _t.Enter("prove", [("goal", _rules.Names[q])]);
            _open[q] = true;
            _goals.Push(q);
            _graph.MarkNode(q, "active");
            for (int r = 0; r < _rules.Premises.Count; r++)
            {
                if (_rules.Conclusion[r] != q)
                {
                    continue;
                }
                _graph.Inspect(_rules.Node(r), q);
                _graph.MarkNode(_rules.Node(r), "frontier");
                bool holds = true;
                foreach (int p in _rules.Premises[r])
                {
                    if (!Prove(p))
                    {
                        holds = false;
                        break;
                    }
                }
                if (holds)
                {
                    _known[q] = true;
                    Used[q] = r;
                    _graph.MarkNode(_rules.Node(r), "done");
                    _graph.MarkEdge(_rules.Node(r), q, "done");
                    _graph.MarkNode(q, "done");
                    break;
                }
                _graph.MarkNode(_rules.Node(r), "rejected");
            }
            if (!_known[q])
            {
                _graph.MarkNode(q, "rejected");
            }
            _goals.Pop();
            _open[q] = false;
            _t.Exit();
            return _known[q];
        }
    }

    /// <summary>Whether the goal follows from the facts and rules, by the method the input names.</summary>
    public static bool Solve(JsonElement input, Tracer t)
    {
        var rules = new Rules(input);
        TracedGraph graph = t.Graph("rules", rules.Drawing(input));
        graph.MarkNode(rules.Goal, "target");
        if (input.GetProperty("method").GetString() == "forward")
        {
            return Forward(rules, graph, t);
        }
        var backward = new BackwardChaining(rules, graph, t);
        if (backward.Prove(rules.Goal))
        {
            t.Note($"{rules.Names[rules.Goal]} is proved: the goal follows from the facts");
            rules.ShowProof(graph, rules.Goal, backward.Used);
            return true;
        }
        t.Note($"Every rule for {rules.Names[rules.Goal]} failed: it does not follow");
        return false;
    }

    public static void Run(JsonElement input, Tracer t) => Solve(input, t);
}

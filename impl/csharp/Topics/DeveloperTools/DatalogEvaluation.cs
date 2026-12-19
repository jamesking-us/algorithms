// Datalog evaluation: derive everything that follows from facts and rules, bottom-up. Naive evaluation
// applies every rule to all facts each round; semi-naive evaluation only joins with the facts that are new.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class DatalogEvaluation
{
    /// <summary>relation(term, ...). A term is the number of a constant, or -1 - v for variable number v.</summary>
    public sealed record Atom(int Relation, int[] Terms);

    /// <summary>head :- body. Every variable of the head also appears in the body.</summary>
    public sealed record Rule(Atom Head, List<Atom> Body, int Variables);

    private static bool Contains(List<int[]> facts, int[] fact) => facts.Any(known => known.SequenceEqual(fact));

    /// <summary>relation(term, ...) as text.</summary>
    private static string Text(JsonElement source) =>
        $"{source[0].GetString()}({string.Join(", ", source.EnumerateArray().Skip(1).Select(term => term.GetString()))})";

    /// <summary>
    /// Facts and rules about the functions of a call graph.
    ///
    /// Constants are the nodes of the graph and an edge u -> v is the fact edge_relation(u, v).
    /// Facts[r] lists the tuples of relation r in the order they were added; a relation is derived if
    /// it is the head of some rule. Derived relations with two columns are shown as tables, those
    /// with one column as marks on the nodes.
    /// </summary>
    public sealed class Engine
    {
        private readonly TracedGraph _graph;
        private readonly Tracer _t;
        private readonly int _n;
        private readonly List<string> _relations = [];
        private readonly List<int> _arity = [];
        private readonly List<List<int[]>> _base = []; // the facts given, by relation
        private readonly int _edgeRelation;
        private readonly List<Rule> _rules = [];
        private readonly List<string> _queryNames = []; // the variables of the query
        private readonly Atom _query;
        private readonly TracedGrid?[] _tables;
        private int _roundsShown;

        public List<string> RuleText { get; } = [];
        public List<List<int[]>> Facts { get; private set; } = [];
        public TracedGrid Firings { get; }

        public Engine(TracedGraph graph, JsonElement input, Tracer t)
        {
            _graph = graph;
            _t = t;
            _n = graph.Size;
            _edgeRelation = Relation(input.GetProperty("edge_relation").GetString()!, 2);
            foreach ((int u, int v, _) in graph.Edges)
            {
                if (!Contains(_base[_edgeRelation], [u, v]))
                {
                    _base[_edgeRelation].Add([u, v]);
                }
            }
            foreach (JsonElement fact in input.GetProperty("facts").EnumerateArray())
            {
                int r = Relation(fact[0].GetString()!, fact.GetArrayLength() - 1);
                int[] constants = fact.EnumerateArray().Skip(1).Select(name => Constant(name.GetString()!)).ToArray();
                if (!Contains(_base[r], constants))  // a relation is a set: a fact given twice counts once
                {
                    _base[r].Add(constants);
                }
            }
            foreach (JsonElement spec in input.GetProperty("rules").EnumerateArray())
            {
                List<string> names = [];
                List<Atom> body = [];
                foreach (JsonElement part in spec.GetProperty("body").EnumerateArray())
                {
                    body.Add(MakeAtom(part, names));
                }
                int bound = names.Count;
                Atom head = MakeAtom(spec.GetProperty("head"), names);
                if (names.Count > bound)
                {
                    throw new ArgumentException("a variable of the head must appear in the body");
                }
                _rules.Add(new Rule(head, body, names.Count));
                RuleText.Add($"{Text(spec.GetProperty("head"))} :- "
                    + string.Join(", ", spec.GetProperty("body").EnumerateArray().Select(Text)));
            }
            _query = MakeAtom(input.GetProperty("query"), _queryNames);
            bool[] derived = new bool[_relations.Count];
            foreach (Rule rule in _rules)
            {
                derived[rule.Head.Relation] = true;
            }
            List<string> labels = Enumerable.Range(0, _n).Select(graph.Label).ToList();
            _tables = new TracedGrid?[_relations.Count];
            for (int r = 0; r < _relations.Count; r++)
            {
                if (derived[r] && _arity[r] == 2)
                {
                    _tables[r] = t.Table(_relations[r], labels, labels);
                }
                if (!derived[r] && _arity[r] == 1)
                {
                    foreach (int[] fact in _base[r])
                    {
                        graph.MarkNode(fact[0], "target");
                    }
                }
            }
            List<string> methods = input.GetProperty("methods").EnumerateArray().Select(m => m.GetString()!).ToList();
            Firings = t.Table("rule firings", [], methods);
        }

        private int Relation(string name, int arity)
        {
            if (!_relations.Contains(name))
            {
                _relations.Add(name);
                _arity.Add(arity);
                _base.Add([]);
            }
            int r = _relations.IndexOf(name);
            if (_arity[r] != arity)
            {
                throw new ArgumentException($"{name} is used with {arity} and with {_arity[r]} terms");
            }
            return r;
        }

        private int Constant(string name)
        {
            for (int u = 0; u < _n; u++)
            {
                if (_graph.Label(u) == name)
                {
                    return u;
                }
            }
            throw new ArgumentException($"{name} is not a function of the graph");
        }

        /// <summary>An atom from ["reaches", "X", "wipe"]: a term that starts with a capital is a variable.</summary>
        private Atom MakeAtom(JsonElement source, List<string> names)
        {
            List<int> terms = [];
            foreach (JsonElement item in source.EnumerateArray().Skip(1))
            {
                string term = item.GetString()!;
                if (term[0] >= 'A' && term[0] <= 'Z')
                {
                    if (!names.Contains(term))
                    {
                        names.Add(term);
                    }
                    terms.Add(-1 - names.IndexOf(term));
                }
                else
                {
                    terms.Add(Constant(term));
                }
            }
            return new Atom(Relation(source[0].GetString()!, source.GetArrayLength() - 1), terms.ToArray());
        }

        /// <summary>
        /// Every way to satisfy the body of a rule, as the values of its variables. Body atom k may only
        /// use the facts of its relation numbered ranges[k].From up to ranges[k].To.
        /// </summary>
        private List<int[]> Matches(Rule rule, List<(int From, int To)> ranges)
        {
            List<int[]> partial = [Enumerable.Repeat(-1, rule.Variables).ToArray()];
            for (int k = 0; k < rule.Body.Count; k++)
            {
                Atom atom = rule.Body[k];
                List<int[]> extended = [];
                foreach (int[] binding in partial)
                {
                    for (int index = ranges[k].From; index < ranges[k].To; index++)
                    {
                        int[] fact = Facts[atom.Relation][index];
                        int[] values = (int[])binding.Clone();
                        bool fits = true;
                        for (int position = 0; position < fact.Length && fits; position++)
                        {
                            int term = atom.Terms[position];
                            if (term >= 0)
                            {
                                fits = term == fact[position];
                            }
                            else if (values[-1 - term] == -1)
                            {
                                values[-1 - term] = fact[position];
                            }
                            else
                            {
                                fits = values[-1 - term] == fact[position];
                            }
                        }
                        if (fits)
                        {
                            extended.Add(values);
                        }
                    }
                }
                partial = extended;
            }
            return partial;
        }

        /// <summary>The constants an atom stands for once its variables have values.</summary>
        private static int[] Ground(Atom atom, int[] values) =>
            atom.Terms.Select(term => term >= 0 ? term : values[-1 - term]).ToArray();

        /// <summary>
        /// One firing: the body is satisfied, so the head follows. It is new only if it is neither a
        /// known fact nor already derived in this round.
        /// </summary>
        private void Fire(Rule rule, int[] values, int round, List<List<int[]>> fresh, bool again)
        {
            foreach (Atom atom in rule.Body)
            {
                if (atom.Relation == _edgeRelation)
                {
                    int[] edge = Ground(atom, values);
                    _graph.Inspect(edge[0], edge[1]);
                    break;
                }
            }
            int r = rule.Head.Relation;
            int[] fact = Ground(rule.Head, values);
            TracedGrid? table = _tables[r];
            if (Contains(Facts[r], fact) || Contains(fresh[r], fact))
            {
                table?.Get(fact[0], fact[1]); // derived before: this firing was wasted work
                return;
            }
            fresh[r].Add(fact);
            if (table is not null)
            {
                if (again)
                {
                    table.Mark(fact[0], fact[1], "done");
                }
                else
                {
                    table.Set(fact[0], fact[1], round);
                }
            }
            else if (_arity[r] == 1)
            {
                _graph.MarkNode(fact[0], "frontier");
            }
        }

        /// <summary>Write the number of firings of a round into the table of counts.</summary>
        private void Record(int round, int column, int count)
        {
            if (round > _roundsShown)
            {
                Firings.AddRow($"round {round}");
                _roundsShown = round;
            }
            Firings.Set(round - 1, column, count);
        }

        /// <summary>
        /// Apply the rules round after round until a round derives nothing new. Returns the number of
        /// rule firings.
        ///
        /// Naive: every body atom ranges over all facts known at the start of the round. Semi-naive: a
        /// rule is run once for each body atom, with that atom restricted to the facts derived in the
        /// round before, the atoms before it over all facts and the atoms after it over the older
        /// facts only, so that no combination of facts is ever joined twice.
        /// </summary>
        public int Evaluate(bool semiNaive, int column)
        {
            Facts = _base.Select(facts => facts.ToList()).ToList();
            int[] old = new int[_relations.Count]; // facts numbered below old[r] were known before the last round
            int total = 0;
            int round = 0;
            while (true)
            {
                round++;
                _t.Set("round", round);
                int[] known = Facts.Select(facts => facts.Count).ToArray();
                List<List<int[]>> fresh = _relations.Select(_ => new List<int[]>()).ToList();
                int count = 0;
                foreach (Rule rule in _rules)
                {
                    if (!semiNaive)
                    {
                        List<(int, int)> all = rule.Body.Select(atom => (0, known[atom.Relation])).ToList();
                        foreach (int[] values in Matches(rule, all))
                        {
                            count++;
                            Fire(rule, values, round, fresh, column > 0);
                        }
                        continue;
                    }
                    for (int freshAtom = 0; freshAtom < rule.Body.Count; freshAtom++)
                    {
                        List<(int, int)> ranges = [];
                        for (int k = 0; k < rule.Body.Count; k++)
                        {
                            int r = rule.Body[k].Relation;
                            if (k < freshAtom)
                            {
                                ranges.Add((0, known[r]));
                            }
                            else if (k == freshAtom)
                            {
                                ranges.Add((old[r], known[r]));
                            }
                            else
                            {
                                ranges.Add((0, old[r]));
                            }
                        }
                        foreach (int[] values in Matches(rule, ranges))
                        {
                            count++;
                            Fire(rule, values, round, fresh, column > 0);
                        }
                    }
                }
                Record(round, column, count);
                total += count;
                int added = 0;
                for (int r = 0; r < _relations.Count; r++)
                {
                    old[r] = known[r];
                    Facts[r].AddRange(fresh[r]);
                    added += fresh[r].Count;
                }
                if (added == 0)
                {
                    break;
                }
            }
            _t.Set("round", null);
            return total;
        }

        /// <summary>The facts that fit the query, as the values of its variables.</summary>
        public List<string> Answer()
        {
            List<string> answers = [];
            foreach (int[] fact in Facts[_query.Relation])
            {
                int[] values = Enumerable.Repeat(-1, _queryNames.Count).ToArray();
                bool fits = true;
                for (int position = 0; position < fact.Length; position++)
                {
                    int term = _query.Terms[position];
                    if (term >= 0)
                    {
                        fits = fits && term == fact[position];
                    }
                    else if (values[-1 - term] == -1)
                    {
                        values[-1 - term] = fact[position];
                    }
                    else
                    {
                        fits = fits && values[-1 - term] == fact[position];
                    }
                }
                if (!fits)
                {
                    continue;
                }
                _tables[_query.Relation]?.Mark(fact[0], fact[1], "path");
                if (values.Length > 0)
                {
                    _graph.MarkNode(values[0], "path");
                }
                answers.Add(string.Join(" ", values.Select(_graph.Label)));
            }
            return answers;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Derived fact about the function");
        t.Legend("done", "Derived again by the second method");
        t.Legend("path", "Answers the query");
        TracedGraph graph = t.Graph("functions", input.GetProperty("functions"));
        var engine = new Engine(graph, input, t);
        foreach (JsonElement fact in input.GetProperty("facts").EnumerateArray())
        {
            if (fact.GetArrayLength() == 2)
            {
                t.Legend("target", $"{fact[0].GetString()} (given)");
                break;
            }
        }
        for (int k = 0; k < engine.RuleText.Count; k++)
        {
            t.Set($"rule {k + 1}", engine.RuleText[k]);
        }
        List<string> methods = input.GetProperty("methods").EnumerateArray().Select(m => m.GetString()!).ToList();
        List<int> totals = [];
        for (int column = 0; column < methods.Count; column++)
        {
            if (column > 0)
            {
                t.Note($"The same facts and rules again, this time {methods[column]}: a cell is marked when its "
                    + "fact is derived");
            }
            totals.Add(engine.Evaluate(methods[column] == "semi-naive", column));
        }
        int row = engine.Firings.AddRow("total");
        for (int column = 0; column < totals.Count; column++)
        {
            engine.Firings.Set(row, column, totals[column]);
        }
        List<string> answers = engine.Answer();
        string query = Text(input.GetProperty("query"));
        if (answers.Count == 0)
        {
            t.Note($"{query} holds for nothing");
        }
        else if (answers[0] == "")
        {
            t.Note($"{query} holds");
        }
        else
        {
            t.Note($"{query} holds for {string.Join(", ", answers)}");
        }
        if (totals.Count == 2)
        {
            t.Note($"Both methods derive the same facts in the same rounds: {methods[0]} fired rules "
                + $"{totals[0]} times, {methods[1]} {totals[1]} times");
        }
    }
}

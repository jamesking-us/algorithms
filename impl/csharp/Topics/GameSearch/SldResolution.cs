// Prolog-style resolution (SLD): answer a query against facts and rules by taking the first goal, trying
// each clause whose head unifies with it in the order written, replacing the goal by that clause's body,
// and going back to the most recent untried clause whenever a goal cannot be resolved.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

/// <summary>A program, a substitution built up by unification, and the trail that lets it be undone.
/// An atom is a predicate name followed by its arguments, each a constant or a variable.</summary>
public sealed class SldResolution
{
    private readonly string[][][] _program;
    private readonly int _depthLimit;
    private readonly int _stepLimit;
    private readonly Tracer _t;
    private readonly Dictionary<string, string> _binding = []; // what each bound variable stands for
    private readonly List<string> _bound = []; // the variables bound so far, in order, so that binding can be undone
    private readonly List<string> _variables = [];
    private readonly int[] _uses;
    private readonly TracedGrid _clauses;
    private readonly TracedSymbolStack _pending; // the goals still to prove, the next one on top
    private readonly TracedSymbolStack _trail;
    private readonly TracedGrid _found;

    public int Steps { get; private set; } // clause heads tried against a goal
    public string Stopped { get; private set; } = ""; // why the search was cut short, if it was
    public List<string[]> Answers { get; } = [];

    public SldResolution(string[][][] program, string[][] query, int depthLimit, int stepLimit, Tracer t)
    {
        _program = program;
        _depthLimit = depthLimit;
        _stepLimit = stepLimit;
        _t = t;
        foreach (string[] atom in query)
        {
            foreach (string term in atom.Skip(1))
            {
                if (IsVariable(term) && !_variables.Contains(term))
                {
                    _variables.Add(term);
                }
            }
        }
        _uses = new int[program.Length];
        _clauses = t.Table("program", [.. program.Select((clause, k) => $"{k + 1}: {ClauseText(clause)}")], ["used"]);
        _pending = t.SymbolStack("goals");
        _trail = t.SymbolStack("bindings");
        List<string> columns = _variables.Count > 0 ? _variables : ["proved"];
        _found = t.Table("answers", [], columns);
    }

    /// <summary>Variables start with a capital letter, as in Prolog; anything else is a constant.</summary>
    private static bool IsVariable(string term) => term[0] >= 'A' && term[0] <= 'Z';

    private static string AtomText(string[] atom) => $"{atom[0]}({string.Join(", ", atom.Skip(1))})";

    private static string ClauseText(string[][] clause) =>
        clause.Length == 1
            ? $"{AtomText(clause[0])}."
            : $"{AtomText(clause[0])} :- {string.Join(", ", clause.Skip(1).Select(AtomText))}.";

    /// <summary>Follow the substitution from a variable to what it stands for now.</summary>
    private string Walk(string term)
    {
        while (_binding.TryGetValue(term, out string? next))
        {
            term = next;
        }
        return term;
    }

    /// <summary>An atom with the substitution applied to its arguments.</summary>
    private string[] Resolved(string[] atom) => [atom[0], .. atom.Skip(1).Select(Walk)];

    private void Bind(string variable, string term)
    {
        _binding[variable] = term;
        _bound.Add(variable);
        _trail.Push($"{variable} = {term}");
    }

    /// <summary>Forget every binding made since `length` variables were bound.</summary>
    private void Undo(int length)
    {
        while (_bound.Count > length)
        {
            _binding.Remove(_bound[^1]);
            _bound.RemoveAt(_bound.Count - 1);
            _trail.Pop();
        }
    }

    /// <summary>
    /// Make a goal and a clause head equal by binding variables, if that is possible.
    /// Bindings made before a mismatch is found are left for the caller to undo.
    /// </summary>
    private bool Unify(string[] goal, string[] head)
    {
        if (goal[0] != head[0] || goal.Length != head.Length)
        {
            return false;
        }
        for (int k = 1; k < goal.Length; k++)
        {
            string a = Walk(goal[k]);
            string b = Walk(head[k]);
            if (a == b)
            {
                continue;
            }
            if (IsVariable(b))
            {
                Bind(b, a);
            }
            else if (IsVariable(a))
            {
                Bind(a, b);
            }
            else
            {
                return false; // two different constants
            }
        }
        return true;
    }

    /// <summary>
    /// A copy of a clause with variables of its own: X becomes X1 at the first step of a derivation,
    /// X2 at the second, and so on. No two steps of one derivation share a depth, so none share a name.
    /// </summary>
    private static string[][] Renamed(string[][] clause, int depth) =>
        [.. clause.Select(atom => atom.Select((term, k) => k > 0 && IsVariable(term) ? $"{term}{depth}" : term).ToArray())];

    private void RecordAnswer()
    {
        string[] values = [.. _variables.Select(Walk)];
        Answers.Add(values);
        int row = _found.AddRow($"answer {Answers.Count}");
        if (_variables.Count == 0)
        {
            _found.SetText(row, 0, "yes");
            _t.Note("Nothing is left to prove: the query holds. Go back for other proofs");
            return;
        }
        for (int k = 0; k < values.Length; k++)
        {
            _found.SetText(row, k, values[k]);
        }
        string shown = string.Join(", ", _variables.Select((variable, k) => $"{variable} = {values[k]}"));
        _t.Note($"Nothing is left to prove: {shown}. Go back for more answers");
    }

    /// <summary>
    /// Prove the goals in order, depth first, recording an answer each time none are left.
    /// The stack on screen holds the same goals, the first of them on top.
    /// </summary>
    private void Solve(List<string[]> goals, int depth)
    {
        if (goals.Count == 0)
        {
            RecordAnswer();
            return;
        }
        string[] goal = Resolved(goals[0]);
        _pending.Pop();
        _t.Set("goal", AtomText(goal));
        if (depth > _depthLimit)
        {
            Stopped = $"Stopped {depth} goals deep: {goal[0]} keeps calling itself with nothing new known. "
                + "Prolog would go on until it ran out of memory";
            return;
        }
        for (int k = 0; k < _program.Length; k++)
        {
            string[][] clause = _program[k];
            if (clause[0][0] != goal[0] || clause[0].Length != goal.Length)
            {
                continue; // another predicate: Prolog's index never looks at it
            }
            if (Steps >= _stepLimit)
            {
                Stopped = $"Stopped after {Steps} resolution steps";
                return;
            }
            Steps++;
            string[][] fresh = Renamed(clause, depth);
            int mark = _bound.Count;
            _clauses.Get(k, 0);
            if (Unify(goal, fresh[0]))
            {
                _uses[k]++;
                _clauses.Set(k, 0, _uses[k]);
                // The goal is replaced by the clause's body, with what is known so far filled in.
                List<string[]> body = [];
                for (int at = 1; at < fresh.Length; at++)
                {
                    body.Add(Resolved(fresh[at]));
                }
                for (int at = body.Count - 1; at >= 0; at--)
                {
                    _pending.Push(AtomText(body[at]));
                }
                List<string[]> rest = [.. body];
                rest.AddRange(goals.Skip(1));
                Solve(rest, depth + 1);
                if (Stopped != "")
                {
                    return;
                }
                // Back here for another way to prove the goal: take the body off again.
                for (int at = 0; at < body.Count; at++)
                {
                    _pending.Pop();
                }
                _t.Set("goal", AtomText(goal));
            }
            Undo(mark);
        }
        // No clause is left for this goal: put it back and fail back to the choice made before it.
        _t.Note($"No clause is left for {AtomText(goal)}: go back to the choice before it");
        _pending.Push(AtomText(goals[0]));
    }

    /// <summary>Run a query and return the finished search: its answers and whether it was cut short.</summary>
    public static SldResolution Answer(JsonElement input, Tracer t)
    {
        string[][] query = [.. input.GetProperty("query").EnumerateArray().Select(Terms)];
        string[][][] program = [.. input.GetProperty("program").EnumerateArray()
            .Select(clause => clause.EnumerateArray().Select(Terms).ToArray())];
        var search = new SldResolution(program, query, input.GetProperty("depth_limit").GetInt32(),
            input.GetProperty("step_limit").GetInt32(), t);
        t.Note($"Query: {string.Join(", ", query.Select(AtomText))}?");
        for (int at = query.Length - 1; at >= 0; at--)
        {
            search._pending.Push(AtomText(query[at]));
        }
        search.Solve([.. query], 1);
        if (search.Stopped == "")
        {
            t.Set("goal", null);
        }
        t.Set("steps", search.Steps);
        if (search.Stopped != "")
        {
            t.Note(search.Stopped);
        }
        else if (search.Answers.Count == 0)
        {
            t.Note("Every clause has been tried and none led to a proof: the answer is no");
        }
        else
        {
            int count = search.Answers.Count;
            t.Note($"No clause is left to try: {count} {(count == 1 ? "answer" : "answers")} in all");
        }
        return search;
    }

    private static string[] Terms(JsonElement atom) => [.. atom.EnumerateArray().Select(term => term.GetString()!)];

    public static void Run(JsonElement input, Tracer t) => Answer(input, t);
}

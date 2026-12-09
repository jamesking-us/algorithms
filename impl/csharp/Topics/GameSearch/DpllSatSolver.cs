// DPLL: decide whether a formula in conjunctive normal form can be made true, by guessing and propagating.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

/// <summary>
/// A formula over variables x1..xn: every clause must have at least one true literal.
/// A literal is a variable number, negative for "not". The table has a row for every clause and
/// a column for every variable, holding +1 or -1 where the variable occurs.
/// </summary>
public sealed class DpllSatSolver
{
    private readonly int _variables;
    private readonly int[][] _clauses;
    private readonly Tracer _t;
    private readonly List<int>[] _occurs; // the clauses each variable is in
    private readonly TracedGrid _table;
    private readonly TracedGrid _assignment;
    private readonly TracedStack _trail;

    public int[] Value { get; } // +1 true, -1 false, 0 not yet decided
    public int Decisions { get; private set; }
    public int Conflicts { get; private set; }

    public DpllSatSolver(int variables, int[][] clauses, Tracer t)
    {
        _variables = variables;
        _clauses = clauses;
        _t = t;
        List<string> names = [.. Enumerable.Range(1, variables).Select(v => $"x{v}")];
        int?[][] signs = [.. clauses.Select(_ => new int?[variables])];
        _occurs = [.. Enumerable.Range(0, variables + 1).Select(_ => new List<int>())];
        for (int c = 0; c < clauses.Length; c++)
        {
            foreach (int literal in clauses[c])
            {
                signs[c][Math.Abs(literal) - 1] = literal > 0 ? 1 : -1;
                _occurs[Math.Abs(literal)].Add(c);
            }
        }
        _table = t.Grid("clauses", JsonSerializer.SerializeToElement(new
        {
            values = signs,
            row_labels = clauses.Select(ClauseText),
            col_labels = names,
        }));
        _assignment = t.Table("assignment", ["value"], names);
        _trail = t.Stack("trail");
        Value = new int[variables + 1];
    }

    private static string LiteralText(int literal) => literal > 0 ? $"x{literal}" : $"¬x{-literal}";

    private static string ClauseText(int[] clause) => string.Join(" ∨ ", clause.Select(LiteralText));

    /// <summary>+1 if the literal is true, -1 if it is false, 0 if its variable is undecided.</summary>
    private int LiteralValue(int literal)
    {
        int value = Value[Math.Abs(literal)];
        return literal > 0 ? value : -value;
    }

    /// <summary>Make a literal true: a guess, or forced by the clauses.</summary>
    private void Assign(int literal, bool decision)
    {
        int v = Math.Abs(literal);
        Value[v] = literal > 0 ? 1 : -1;
        _trail.Push(literal);
        _assignment.Set(0, v - 1, literal > 0 ? 1 : 0);
        _assignment.Mark(0, v - 1, decision ? "pivot" : "path");
        foreach (int c in _occurs[v])
        {
            _table.Mark(c, v - 1, LiteralValue(SignIn(c, v)) > 0 ? "done" : "rejected");
        }
    }

    /// <summary>The literal of variable v in clause c.</summary>
    private int SignIn(int c, int v)
    {
        foreach (int literal in _clauses[c])
        {
            if (Math.Abs(literal) == v)
            {
                return literal;
            }
        }
        return 0;
    }

    /// <summary>Take back every assignment made since the trail was `depth` long.</summary>
    private void Undo(int depth)
    {
        while (_trail.Count > depth)
        {
            int v = Math.Abs(_trail.Pop());
            Value[v] = 0;
            _assignment.Clear(0, v - 1);
            _assignment.Mark(0, v - 1, "idle");
            foreach (int c in _occurs[v])
            {
                _table.Mark(c, v - 1, "idle");
            }
        }
    }

    private bool Satisfied(int c) => _clauses[c].Any(literal => LiteralValue(literal) > 0);

    /// <summary>The literals of a clause whose variables are undecided.</summary>
    private List<int> OpenLiterals(int c) => [.. _clauses[c].Where(literal => LiteralValue(literal) == 0)];

    /// <summary>Make every forced assignment. Returns false if some clause can no longer be satisfied.</summary>
    private bool Propagate()
    {
        while (true)
        {
            bool forced = false;
            for (int c = 0; c < _clauses.Length; c++)
            {
                if (Satisfied(c))
                {
                    continue;
                }
                List<int> left = OpenLiterals(c);
                if (left.Count == 0)
                {
                    Conflicts++;
                    _t.Set("conflicts", Conflicts);
                    _t.Note($"Every literal of {ClauseText(_clauses[c])} is false: a conflict");
                    return false;
                }
                if (left.Count == 1)
                {
                    // A unit clause: its last literal must be true.
                    _table.Mark(c, Math.Abs(left[0]) - 1, "active");
                    _t.Note($"Only {LiteralText(left[0])} is left in {ClauseText(_clauses[c])}: it must be true");
                    Assign(left[0], false);
                    forced = true;
                    break;
                }
            }
            if (forced)
            {
                continue;
            }
            // A pure literal: a variable that occurs with only one sign in the clauses still open.
            for (int v = 1; v <= _variables; v++)
            {
                if (Value[v] != 0)
                {
                    continue;
                }
                int signs = 0; // bit 1: occurs positive, bit 2: occurs negative
                foreach (int c in _occurs[v])
                {
                    if (!Satisfied(c))
                    {
                        signs |= SignIn(c, v) > 0 ? 1 : 2;
                    }
                }
                if (signs == 1 || signs == 2)
                {
                    int literal = signs == 1 ? v : -v;
                    _t.Note($"x{v} occurs only as {LiteralText(literal)} in the open clauses: make it true");
                    Assign(literal, false);
                    forced = true;
                    break;
                }
            }
            if (!forced)
            {
                return true;
            }
        }
    }

    /// <summary>Propagate, then guess a variable both ways in turn, backtracking from conflicts.</summary>
    public bool Solve()
    {
        if (!Propagate())
        {
            return false;
        }
        int undecided = 0;
        for (int c = 0; c < _clauses.Length; c++)
        {
            if (!Satisfied(c))
            {
                undecided = Math.Abs(OpenLiterals(c)[0]); // a variable of the first open clause
                break;
            }
        }
        if (undecided == 0)
        {
            return true; // every clause is satisfied
        }
        foreach (int literal in new[] { undecided, -undecided })
        {
            int depth = _trail.Count;
            Decisions++;
            _t.Set("decisions", Decisions);
            _t.Note($"Guess x{undecided} = {(literal > 0 ? "true" : "false")}");
            Assign(literal, true);
            if (Solve())
            {
                return true;
            }
            Undo(depth);
        }
        return false;
    }

    private static string Tally(int decisions, int conflicts)
    {
        string guesses = decisions == 1 ? "1 guess" : $"{decisions} guesses";
        string clashes = conflicts == 1 ? "1 conflict" : $"{conflicts} conflicts";
        return $"{guesses}, {clashes}";
    }

    /// <summary>A satisfying assignment (+1 true, -1 false, 0 either, for x1..xn), or null if there is none.</summary>
    public static int[]? Satisfiable(int variables, int[][] clauses, Tracer t)
    {
        t.Legend("pivot", "Guess");
        t.Legend("path", "Forced");
        t.Legend("done", "True");
        t.Legend("rejected", "False");
        var dpll = new DpllSatSolver(variables, clauses, t);
        if (!dpll.Solve())
        {
            t.Note($"Unsatisfiable: every guess ends in a conflict ({Tally(dpll.Decisions, dpll.Conflicts)})");
            return null;
        }
        t.Note($"Satisfiable: every clause has a true literal ({Tally(dpll.Decisions, dpll.Conflicts)})");
        return dpll.Value[1..];
    }

    public static void Run(JsonElement input, Tracer t) =>
        Satisfiable(input.GetProperty("variables").GetInt32(),
            [.. input.GetProperty("clauses").EnumerateArray()
                .Select(clause => clause.EnumerateArray().Select(literal => literal.GetInt32()).ToArray())],
            t);
}

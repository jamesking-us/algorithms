// Conflict-driven clause learning (CDCL): a SAT solver that guesses and propagates like DPLL, but after
// each conflict works out which earlier assignments caused it, records that as a new clause, and jumps
// straight back to the level where the new clause forces a value. With learning switched off it is plain
// chronological backtracking, for comparison.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

/// <summary>
/// A formula over variables x1..xn: every clause must have at least one true literal.
/// A literal is a variable number, negative for "not". The trail lists the literals made true, in order;
/// each has a decision level (how many guesses were in force when it was made) and, unless it was a
/// guess, a reason: the clause that forced it.
/// </summary>
public sealed class CdclSatSolver
{
    private readonly Tracer _t;
    private readonly List<List<int>> _clauses = [];
    private readonly List<string> _names = []; // c1, c2, ... for the formula's clauses and L1, L2, ... for learned ones
    private readonly TracedGrid _table;
    private readonly TracedSymbolStack _shown;
    private readonly int[] _levelOf;
    private readonly int[] _reason; // the clause that forced the variable, -1 for a guess
    private readonly List<int> _trail = [];
    private readonly List<int> _levelStart = []; // the length of the trail when each guess was made
    private readonly List<bool> _flipped = []; // without learning: whether a level's guess has been tried both ways
    private int _learned;

    public int[] Value { get; } // +1 true, -1 false, 0 not yet decided
    public int Decisions { get; private set; }
    public int Conflicts { get; private set; }

    public CdclSatSolver(int variables, int[][] clauses, Tracer t)
    {
        _t = t;
        _table = t.Table("clauses", [], [.. Enumerable.Range(1, variables).Select(v => $"x{v}")]);
        _shown = t.SymbolStack("trail");
        Value = new int[variables + 1];
        _levelOf = new int[variables + 1];
        _reason = new int[variables + 1];
        Array.Fill(_reason, -1);
        foreach (int[] clause in clauses)
        {
            AddClause([.. clause], $"c{_clauses.Count + 1}");
        }
    }

    private static string LiteralText(int literal) => literal > 0 ? $"x{literal}" : $"¬x{-literal}";

    private static string ClauseText(List<int> clause) =>
        clause.Count == 0 ? "the empty clause" : string.Join(" ∨ ", clause.Select(LiteralText));

    /// <summary>
    /// The resolvent of two clauses on a variable that one has plainly and the other negated:
    /// every other literal of both, each once, the first clause's literals first.
    /// </summary>
    private static List<int> Resolve(List<int> clause, List<int> reason, int variable)
    {
        List<int> result = [.. clause.Where(literal => Math.Abs(literal) != variable)];
        foreach (int literal in reason)
        {
            if (Math.Abs(literal) != variable && !result.Contains(literal))
            {
                result.Add(literal);
            }
        }
        return result;
    }

    /// <summary>Append a clause to the formula and to the table: +1 or -1 where a variable occurs.</summary>
    private int AddClause(List<int> clause, string name)
    {
        int row = _table.AddRow($"{name}: {ClauseText(clause)}");
        foreach (int literal in clause)
        {
            _table.Set(row, Math.Abs(literal) - 1, literal > 0 ? 1 : -1);
        }
        _clauses.Add(clause);
        _names.Add(name);
        return row;
    }

    private int Level => _levelStart.Count;

    private int LevelOf(int literal) => _levelOf[Math.Abs(literal)];

    /// <summary>+1 if the literal is true, -1 if it is false, 0 if its variable is undecided.</summary>
    private int LiteralValue(int literal)
    {
        int value = Value[Math.Abs(literal)];
        return literal > 0 ? value : -value;
    }

    /// <summary>Make a literal true at the current level: a guess (reason -1), or forced by a clause.</summary>
    private void Assign(int literal, int reason)
    {
        int v = Math.Abs(literal);
        Value[v] = literal > 0 ? 1 : -1;
        _levelOf[v] = Level;
        _reason[v] = reason;
        _trail.Add(literal);
        string why = reason == -1 ? "guess" : _names[reason];
        _shown.Push($"{LiteralText(literal)} @{Level} {why}");
        for (int c = 0; c < _clauses.Count; c++)
        {
            if (_clauses[c].Contains(literal))
            {
                _table.Mark(c, v - 1, "done");
            }
            else if (_clauses[c].Contains(-literal))
            {
                _table.Mark(c, v - 1, "visited");
            }
        }
    }

    /// <summary>Take back every assignment made since the trail was `length` long.</summary>
    private void UndoTo(int length)
    {
        while (_trail.Count > length)
        {
            int literal = _trail[^1];
            _trail.RemoveAt(_trail.Count - 1);
            int v = Math.Abs(literal);
            _shown.Pop();
            Value[v] = 0;
            for (int c = 0; c < _clauses.Count; c++)
            {
                if (_clauses[c].Contains(literal) || _clauses[c].Contains(-literal))
                {
                    _table.Mark(c, v - 1, "idle");
                }
            }
        }
    }

    /// <summary>Drop every decision level above `level`.</summary>
    private void JumpBack(int level)
    {
        if (level < Level)
        {
            UndoTo(_levelStart[level]);
            _levelStart.RemoveRange(level, _levelStart.Count - level);
            _flipped.RemoveRange(level, _flipped.Count - level);
        }
        _t.Set("level", Level);
    }

    private bool Satisfied(int c) => _clauses[c].Any(literal => LiteralValue(literal) > 0);

    /// <summary>Make every forced assignment. Returns the number of a clause with every literal false, or -1.</summary>
    private int Propagate()
    {
        bool changed = true;
        while (changed)
        {
            changed = false;
            for (int c = 0; c < _clauses.Count; c++)
            {
                if (Satisfied(c))
                {
                    continue;
                }
                List<int> left = [.. _clauses[c].Where(literal => LiteralValue(literal) == 0)];
                if (left.Count == 0)
                {
                    return c;
                }
                if (left.Count == 1)
                {
                    // A unit clause: its last literal must be true, and the clause is the reason.
                    Assign(left[0], c);
                    changed = true;
                }
            }
        }
        return -1;
    }

    /// <summary>Guess true for the lowest-numbered undecided variable. False if every clause is already satisfied.</summary>
    private bool Decide()
    {
        bool open = false;
        for (int c = 0; c < _clauses.Count; c++)
        {
            if (!Satisfied(c))
            {
                open = true;
            }
        }
        if (!open)
        {
            return false;
        }
        int v = 1;
        while (Value[v] != 0)
        {
            v++;
        }
        _levelStart.Add(_trail.Count);
        _flipped.Add(false);
        Decisions++;
        _t.Set("decisions", Decisions);
        _t.Set("level", Level);
        Assign(v, -1);
        return true;
    }

    /// <summary>
    /// Work back from a conflict to a clause that the formula implies and that rules it out.
    /// Start from the clause with every literal false. While it has more than one literal from the
    /// current level, resolve it with the reason of the one assigned last. What is left has a single
    /// literal from the current level: the first unique implication point. At level 0 nothing was
    /// guessed, so the resolving goes on until no literal is left at all.
    /// </summary>
    private List<int> Analyse(int conflict)
    {
        List<int> clause = [.. _clauses[conflict]];
        _t.Set("resolvent", ClauseText(clause));
        int position = _trail.Count - 1;
        int keep = Level > 0 ? 1 : 0;
        while (clause.Count(literal => LevelOf(literal) == Level) > keep)
        {
            while (!clause.Contains(-_trail[position]))
            {
                position--;
            }
            int v = Math.Abs(_trail[position]);
            int because = _reason[v];
            _table.Mark(because, v - 1, "active");
            clause = Resolve(clause, _clauses[because], v);
            _t.Note($"{LiteralText(_trail[position])} was forced by {_names[because]}: resolving on x{v} leaves {ClauseText(clause)}");
            _t.Set("resolvent", ClauseText(clause));
            _table.Mark(because, v - 1, "done");
        }
        return clause;
    }

    /// <summary>
    /// Add a learned clause, jump back to the deepest level of its other literals, and make its
    /// one literal from the conflict level true: the clause now forces it.
    /// </summary>
    private void Learn(List<int> clause)
    {
        int asserting = 0;
        int back = 0;
        foreach (int literal in clause)
        {
            if (LevelOf(literal) == Level)
            {
                asserting = literal;
            }
            else if (LevelOf(literal) > back)
            {
                back = LevelOf(literal);
            }
        }
        _learned++;
        _t.Note($"Learn L{_learned}: {ClauseText(clause)}. Jump back to level {back}, where it forces {LiteralText(asserting)}");
        JumpBack(back);
        int row = AddClause(clause, $"L{_learned}");
        foreach (int literal in clause)
        {
            if (literal != asserting)
            {
                _table.Mark(row, Math.Abs(literal) - 1, "visited");
            }
        }
        _t.Set("resolvent", null);
        Assign(asserting, row);
    }

    /// <summary>
    /// Without learning: return to the most recent guess not yet tried both ways and flip it.
    /// False if there is none left.
    /// </summary>
    private bool Backtrack()
    {
        while (Level > 0 && _flipped[^1])
        {
            JumpBack(Level - 1);
        }
        if (Level == 0)
        {
            return false;
        }
        int guess = _trail[_levelStart[^1]];
        _t.Note($"Take back the latest guess not yet tried both ways, x{Math.Abs(guess)}, and try it false");
        UndoTo(_levelStart[^1]);
        _flipped[^1] = true;
        _t.Set("level", Level);
        Assign(-guess, -1);
        return true;
    }

    /// <summary>Propagate, guess, and on every conflict either learn a clause and jump back, or backtrack.</summary>
    public bool Solve(bool learning)
    {
        _t.Set("level", 0);
        while (true)
        {
            int conflict = Propagate();
            if (conflict == -1)
            {
                if (!Decide())
                {
                    return true;
                }
                continue;
            }
            Conflicts++;
            _t.Set("conflicts", Conflicts);
            foreach (int literal in _clauses[conflict])
            {
                _table.Mark(conflict, Math.Abs(literal) - 1, "target");
            }
            _t.Note($"Conflict: every literal of {_names[conflict]} is false");
            List<int> clause = [];
            if (learning)
            {
                clause = Analyse(conflict);
            }
            foreach (int literal in _clauses[conflict])
            {
                _table.Mark(conflict, Math.Abs(literal) - 1, "visited");
            }
            if (!learning)
            {
                if (!Backtrack())
                {
                    return false;
                }
            }
            else if (clause.Count == 0)
            {
                return false;
            }
            else
            {
                Learn(clause);
            }
        }
    }

    private string Tally()
    {
        string guesses = Decisions == 1 ? "1 guess" : $"{Decisions} guesses";
        string clashes = Conflicts == 1 ? "1 conflict" : $"{Conflicts} conflicts";
        return $"{guesses}, {clashes}";
    }

    /// <summary>A satisfying assignment (+1 true, -1 false, 0 either, for x1..xn), or null if there is none.</summary>
    public static int[]? Satisfiable(int variables, int[][] clauses, bool learning, Tracer t)
    {
        t.Legend("done", "True");
        t.Legend("visited", "False");
        t.Legend("target", "Conflict");
        t.Legend("active", "Resolved on");
        var solver = new CdclSatSolver(variables, clauses, t);
        if (solver.Solve(learning))
        {
            t.Note($"Satisfiable: every clause has a true literal ({solver.Tally()})");
            return solver.Value[1..];
        }
        if (learning)
        {
            t.Note($"Resolving reached the empty clause, which nothing satisfies: unsatisfiable ({solver.Tally()})");
        }
        else
        {
            t.Note($"Unsatisfiable: every guess has failed both ways ({solver.Tally()})");
        }
        return null;
    }

    public static void Run(JsonElement input, Tracer t) =>
        Satisfiable(input.GetProperty("variables").GetInt32(),
            [.. input.GetProperty("clauses").EnumerateArray()
                .Select(clause => clause.EnumerateArray().Select(literal => literal.GetInt32()).ToArray())],
            input.GetProperty("learning").GetBoolean(), t);
}

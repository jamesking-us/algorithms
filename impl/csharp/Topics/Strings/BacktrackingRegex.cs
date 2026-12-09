// Regular expressions by backtracking: try one way to match, and when it fails, go back and try the next.
using System.Text.Json;
using Algoviz;

namespace Topics.Strings;

/// <summary>
/// Matches a whole text against an expression of characters, <c>.</c> and the repetitions <c>*</c>, <c>+</c> and <c>?</c>.
/// A repetition applies to the single character or <c>.</c> before it. Repetitions are greedy:
/// they try to take as many characters as they can, and give them back one at a time.
/// </summary>
public sealed class BacktrackingRegex
{
    private readonly TracedText _regex;
    private readonly TracedText _text;
    private readonly Tracer _t;
    private int _calls;

    public BacktrackingRegex(TracedText regex, TracedText text, Tracer t)
    {
        (_regex, _text, _t) = (regex, text, t);
    }

    /// <summary>Does the character or <c>.</c> at regex[r] match text[i]?</summary>
    private bool One(int r, int i)
    {
        if (i >= _text.Length) return false;
        if (_regex.Peek(r) == '.') return true;
        return _regex.Equal(r, _text, i);
    }

    /// <summary>Does regex[r:] match all of text[i:]? Tries each choice in turn, most greedy first.</summary>
    private bool MatchHere(int r, int i)
    {
        _calls++;
        _t.Enter("match", [("r", r), ("i", i)]);
        _t.Set("calls", _calls);
        _regex.Pointer("r", r);
        _text.Pointer("i", i);
        bool found = Attempt(r, i);
        _t.Exit();
        return found;
    }

    private bool Attempt(int r, int i)
    {
        if (r == _regex.Length)
        {
            return i == _text.Length; // the expression is used up: the text must be too
        }
        char op = r + 1 < _regex.Length ? _regex.Peek(r + 1) : '\0';
        if (op is not ('?' or '*' or '+')) // a single character or `.`
        {
            return One(r, i) && MatchHere(r + 1, i + 1);
        }
        // A repetition: the range named after it shows the characters it has taken.
        string piece = $"{_regex.Peek(r)}{op} at {r}";
        if (op == '?') // take one, or else take none
        {
            if (One(r, i))
            {
                _text.Range(piece, i, i);
                if (MatchHere(r + 2, i + 1)) return true;
                _text.Range(piece, i, i - 1);
            }
            return MatchHere(r + 2, i);
        }
        // * and +: take as many as possible, then give them back one at a time.
        int fewest = op == '+' ? 1 : 0;
        int most = 0;
        while (One(r, i + most)) most++;
        for (int taken = most; taken >= fewest; taken--)
        {
            _text.Range(piece, i, i + taken - 1); // empty, and so not shown, when nothing is taken
            if (MatchHere(r + 2, i + taken)) return true;
        }
        if (fewest > 0)
        {
            _text.Range(piece, i, i - 1); // + never tries taking none, so its range is still showing
        }
        return false;
    }

    public bool Matches()
    {
        bool found = MatchHere(0, 0);
        _regex.Pointer("r", -1);
        _text.Pointer("i", -1);
        if (found)
        {
            _text.Range("match", 0, _text.Length - 1);
            _t.Note($"It matches, after {_calls} calls");
        }
        else
        {
            _t.Note($"Every choice has been tried, in {_calls} calls: no match");
        }
        return found;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedText regex = t.Text("regex", input.GetProperty("regex").GetString()!);
        TracedText text = t.Text("text", input.GetProperty("text").GetString()!);
        new BacktrackingRegex(regex, text, t).Matches();
    }
}

// Parsing streamed tool arguments: the JSON object of a tool call arrives in fragments that cut it
// anywhere, even inside a string escape or a number. An incremental parser reads one character at a time,
// keeping a state and a stack of the containers still open, so that after every fragment it can say which
// top-level fields are complete and usable, which is still arriving, and, if the stream stops or breaks,
// exactly where.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class StreamingJsonParser
{
    private const int Status = 0, Chars = 1; // the columns of the fields table

    public enum State
    {
        Start, FirstKey, Key, Colon, Value, FirstItem, AfterValue, String, Escape, Unicode, Literal,
        Minus, Zero, Integer, Point, Fraction, Exponent, ExponentSign, ExponentDigits, End,
    }

    private static bool IsDigit(char ch) => ch >= '0' && ch <= '9';

    private static bool InNumber(State state) => state >= State.Minus && state <= State.ExponentDigits;

    /// <summary>The states in which a number may stop.</summary>
    private static bool EndedNumber(State state) =>
        state is State.Zero or State.Integer or State.Fraction or State.ExponentDigits;

    /// <summary>A JSON parser that can be fed one character at a time. Its whole memory is the state, the
    /// stack of open containers and a few counters, so it can stop after any character and go on with the
    /// next.</summary>
    public sealed class StreamParser(TracedSymbolStack stack, TracedGrid fields, IEnumerable<string> names)
    {
        // `stack` holds "{" or "[" for every container still open, innermost on top.
        private bool _isKey; // the string being read is a key, not a value
        private int _keyStart;
        private string _literal = ""; // the rest of true, false or null still to come
        private int _hexLeft; // hexadecimal digits of a unicode escape still to come
        private int _keyRow = -1; // the row of the top-level key read last

        public State State { get; private set; } = State.Start;
        public string Text { get; private set; } = ""; // everything received so far
        public string Error { get; private set; } = ""; // what was expected where the input went wrong
        public List<string> Names { get; } = [.. names]; // the top-level fields: the rows of the table
        public List<string> Values { get; } = [.. names.Select(_ => "")]; // each complete value's text, "" until then
        public int Field { get; private set; } = -1; // the row of the field whose value is arriving, -1 between values
        public int ValueStart { get; private set; }
        public int NumberStart { get; private set; }

        /// <summary>Consume one character. False if no JSON object can continue this way.</summary>
        public bool Feed(char ch)
        {
            int pos = Text.Length;
            Text += ch;
            if (InNumber(State))
            {
                if (Number(ch))
                {
                    return true;
                }
                if (!EndedNumber(State))
                {
                    return Fail("a digit");
                }
                EndValue(pos); // the number ended before this character, which is still to be dealt with
            }
            State state = State;
            if (state == State.String)
            {
                if (ch == '"')
                {
                    if (_isKey)
                    {
                        EndKey(pos);
                    }
                    else
                    {
                        EndValue(pos + 1);
                    }
                }
                else if (ch == '\\')
                {
                    State = State.Escape;
                }
                else if (ch < ' ')
                {
                    return Fail("no control character inside a string");
                }
                return true;
            }
            if (state == State.Escape)
            {
                if (ch == 'u')
                {
                    State = State.Unicode;
                    _hexLeft = 4;
                }
                else if ("\"\\/bfnrt".Contains(ch))
                {
                    State = State.String;
                }
                else
                {
                    return Fail("one of \" \\ / b f n r t u after a backslash");
                }
                return true;
            }
            if (state == State.Unicode)
            {
                if (!"0123456789abcdefABCDEF".Contains(ch))
                {
                    return Fail("a hexadecimal digit");
                }
                _hexLeft--;
                if (_hexLeft == 0)
                {
                    State = State.String;
                }
                return true;
            }
            if (state == State.Literal)
            {
                if (ch != _literal[0])
                {
                    return Fail($"\"{_literal[0]}\"");
                }
                _literal = _literal[1..];
                if (_literal == "")
                {
                    EndValue(pos + 1);
                }
                return true;
            }
            if (" \t\n\r".Contains(ch)) // between tokens, white space means nothing
            {
                return true;
            }
            if (state == State.Start)
            {
                if (ch != '{')
                {
                    return Fail("{ to open the arguments");
                }
                stack.Push("{");
                State = State.FirstKey;
            }
            else if (state is State.FirstKey or State.Key)
            {
                if (ch == '"')
                {
                    _isKey = true;
                    _keyStart = pos + 1;
                    State = State.String;
                }
                else if (ch == '}' && state == State.FirstKey)
                {
                    Close(pos);
                }
                else
                {
                    return Fail("a key in double quotes" + (state == State.FirstKey ? " or }" : ""));
                }
            }
            else if (state == State.Colon)
            {
                if (ch != ':')
                {
                    return Fail(":");
                }
                State = State.Value;
            }
            else if (state is State.Value or State.FirstItem)
            {
                if (ch == ']' && state == State.FirstItem)
                {
                    Close(pos);
                }
                else
                {
                    return BeginValue(ch, pos);
                }
            }
            else if (state == State.AfterValue)
            {
                bool inObject = stack.Top == "{";
                if (ch == ',')
                {
                    State = inObject ? State.Key : State.Value;
                }
                else if ((ch == '}' && inObject) || (ch == ']' && !inObject))
                {
                    Close(pos);
                }
                else
                {
                    return Fail(inObject ? ", or }" : ", or ]");
                }
            }
            else // State.End
            {
                return Fail("nothing after the closing }");
            }
            return true;
        }

        private bool BeginValue(char ch, int pos)
        {
            if (stack.Count == 1) // directly inside the arguments object: a field's value starts here
            {
                Field = _keyRow;
                ValueStart = pos;
                Values[Field] = "";
                fields.SetText(Field, Status, "part");
                fields.Mark(Field, Status, "active");
            }
            if (ch == '"')
            {
                _isKey = false;
                State = State.String;
            }
            else if (ch == '{')
            {
                stack.Push("{");
                State = State.FirstKey;
            }
            else if (ch == '[')
            {
                stack.Push("[");
                State = State.FirstItem;
            }
            else if (ch == '-' || IsDigit(ch))
            {
                NumberStart = pos;
                State = ch == '-' ? State.Minus : ch == '0' ? State.Zero : State.Integer;
            }
            else if (ch == 't')
            {
                State = State.Literal;
                _literal = "rue";
            }
            else if (ch == 'f')
            {
                State = State.Literal;
                _literal = "alse";
            }
            else if (ch == 'n')
            {
                State = State.Literal;
                _literal = "ull";
            }
            else
            {
                return Fail("a value");
            }
            return true;
        }

        /// <summary>Take the next character of a number if it can be one. A number is an optional minus,
        /// then 0 or digits that do not start with 0, then optionally a point and digits, then optionally
        /// an exponent.</summary>
        private bool Number(char ch)
        {
            State state = State;
            bool digit = IsDigit(ch);
            if (state == State.Minus)
            {
                if (!digit)
                {
                    return false;
                }
                State = ch == '0' ? State.Zero : State.Integer;
            }
            else if (state is State.Zero or State.Integer or State.Fraction)
            {
                if (digit && state != State.Zero)
                {
                    return true;
                }
                if (ch == '.' && state != State.Fraction)
                {
                    State = State.Point;
                }
                else if (ch == 'e' || ch == 'E')
                {
                    State = State.Exponent;
                }
                else
                {
                    return false;
                }
            }
            else if (state == State.Point)
            {
                if (!digit)
                {
                    return false;
                }
                State = State.Fraction;
            }
            else if (state == State.Exponent && (ch == '+' || ch == '-'))
            {
                State = State.ExponentSign;
            }
            else // after the e, after its sign, or among the exponent's digits
            {
                if (!digit)
                {
                    return false;
                }
                State = State.ExponentDigits;
            }
            return true;
        }

        private void EndKey(int pos)
        {
            State = State.Colon;
            if (stack.Count != 1)
            {
                return;
            }
            string name = Text[_keyStart..pos];
            _keyRow = -1;
            for (int row = 0; row < Names.Count; row++)
            {
                if (Names[row] == name)
                {
                    _keyRow = row;
                }
            }
            if (_keyRow < 0) // a field nobody announced
            {
                _keyRow = fields.AddRow(name);
                Names.Add(name);
                Values.Add("");
            }
        }

        /// <summary>A value is complete; `end` is the position just after its last character.</summary>
        private void EndValue(int end)
        {
            State = State.AfterValue;
            if (stack.Count == 1)
            {
                Values[Field] = Text[ValueStart..end];
                fields.SetText(Field, Status, "done");
                fields.Mark(Field, Status, "done");
                fields.Set(Field, Chars, end - ValueStart);
                Field = -1;
            }
        }

        private void Close(int pos)
        {
            stack.Pop();
            if (stack.IsEmpty)
            {
                State = State.End;
            }
            else
            {
                EndValue(pos + 1);
            }
        }

        private bool Fail(string expected)
        {
            Error = expected;
            return false;
        }
    }

    /// <summary>Feed the fragments to a parser. Return how it ended ("complete", "cut off" or
    /// "malformed"), the names of the fields, their values ("" for a field that is not complete), and the
    /// position of the character that was rejected (-1 if none was).</summary>
    public static (string Outcome, List<string> Names, List<string> Values, int Bad) ParseStream(
        IReadOnlyList<string> fragments, IReadOnlyList<string> names, Tracer t)
    {
        int width = 1;
        foreach (string fragment in fragments)
        {
            width = Math.Max(width, fragment.Length);
        }
        TracedGrid stream = t.Table("stream", [], Enumerable.Range(1, width).Select(c => c.ToString()).ToList());
        TracedSymbolStack stack = t.SymbolStack("open containers");
        TracedGrid fields = t.Table("fields", names, ["status", "chars"]);
        for (int row = 0; row < names.Count; row++)
        {
            fields.SetText(row, Status, "-");
        }
        var parser = new StreamParser(stack, fields, names);
        bool warned = false;
        for (int k = 0; k < fragments.Count; k++)
        {
            string fragment = fragments[k];
            int row = stream.AddRow($"fragment {k + 1}");
            for (int c = 0; c < fragment.Length; c++)
            {
                stream.SetText(row, c, fragment[c].ToString());
            }
            for (int c = 0; c < fragment.Length; c++)
            {
                if (!parser.Feed(fragment[c]))
                {
                    stream.Mark(row, c, "rejected");
                    int bad = parser.Text.Length - 1;
                    if (parser.Field >= 0)
                    {
                        fields.SetText(parser.Field, Status, "bad");
                        fields.Mark(parser.Field, Status, "rejected");
                    }
                    t.Note($"Malformed at character {bad + 1}: \"{fragment[c]}\" where the parser expected "
                        + $"{parser.Error}. The call is rejected");
                    return ("malformed", parser.Names, parser.Values, bad);
                }
                stream.Mark(row, c, "visited");
            }
            t.Set("complete fields", parser.Values.Count(value => value != ""));
            if (parser.Field >= 0)
            {
                fields.Set(parser.Field, Chars, parser.Text.Length - parser.ValueStart);
            }
            if (EndedNumber(parser.State) && k + 1 < fragments.Count && !warned)
            {
                warned = true;
                t.Note($"The fragment ends with the number {parser.Text[parser.NumberStart..]}, but more digits may "
                    + "follow: a number is complete only when the character after it arrives");
            }
        }
        if (parser.State == State.End)
        {
            t.Note("The closing } arrived: every field is complete and the call can run");
            return ("complete", parser.Names, parser.Values, -1);
        }
        if (parser.Field >= 0)
        {
            fields.SetText(parser.Field, Status, "cut");
            fields.Mark(parser.Field, Status, "rejected");
        }
        List<string> usable = parser.Names.Where((_, row) => parser.Values[row] != "").ToList();
        string cut = parser.Field >= 0
            ? $"\"{parser.Names[parser.Field]}\" was cut short and must be discarded"
            : "it ends between fields";
        t.Note($"The stream stopped with {stack.Count} {(stack.Count == 1 ? "container" : "containers")} open: {cut}. "
            + $"Complete: {(usable.Count > 0 ? string.Join(", ", usable) : "nothing")}");
        return ("cut off", parser.Names, parser.Values, -1);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("visited", "Read");
        t.Legend("active", "Arriving");
        t.Legend("done", "Complete");
        t.Legend("rejected", "Rejected");
        List<string> fragments = input.GetProperty("fragments").EnumerateArray().Select(f => f.GetString()!).ToList();
        List<string> names = input.GetProperty("fields").EnumerateArray().Select(f => f.GetString()!).ToList();
        ParseStream(fragments, names, t);
    }
}

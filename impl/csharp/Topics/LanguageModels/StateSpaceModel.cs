// A state-space layer: a fixed-size state updated once per token by a linear recurrence, h = a*h + b*u, where
// a says how much of the old state is kept and b how much of the token's input u is written. With a and b fixed,
// every channel forgets at its own steady rate whatever arrives. In the selective version a and b are computed
// from the token itself through gates, so a marked token can be written and then kept, and another token can wipe
// the state. The task is scripted: remember the value of the token marked with a star and give it at the "?".
// Causal attention over the same tokens is run for comparison: it finds the value too, but it keeps every token
// and reads all of them for every new one, while the state's work per token never grows.
//
// The channels, gate weights and attention scores are set by hand in the input: the recurrence and the gates
// are the real mechanism, at toy size.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class StateSpaceModel
{
    private const int Keep = 0, Write = 1, State = 2; // the columns of the state table

    /// <summary>The number to two decimal places without trailing zeros, written the same way in every language.</summary>
    public static string Decimal(double value)
    {
        long hundredths = (long)(Math.Abs(value) * 100.0 + 0.5);
        string text = (hundredths / 100).ToString();
        if (hundredths % 100 != 0)
        {
            text += "." + (hundredths % 100 / 10);
            if (hundredths % 10 != 0)
            {
                text += hundredths % 10;
            }
        }
        return value < 0.0 && hundredths > 0 ? "-" + text : text;
    }

    /// <summary>A token: a digit, a starred digit to remember ("*7"), a wipe ("x") or the question ("?").</summary>
    public sealed class Token
    {
        public string Text { get; }
        public bool Star { get; }
        public bool Wipe { get; }
        public bool Query { get; }
        public int Value { get; }

        public Token(string text)
        {
            Text = text;
            Star = text.StartsWith('*');
            Wipe = text == "x";
            Query = text == "?";
            Value = Star ? int.Parse(text[1..]) : (Wipe || Query ? 0 : int.Parse(text));
        }
    }

    /// <summary>A gate between 0 and 1: the sigmoid of a bias plus a weight for each feature the token has.</summary>
    public static double Gate(double[] weights, Token token)
    {
        double total = weights[0];
        if (token.Star)
        {
            total += weights[1];
        }
        if (token.Wipe)
        {
            total += weights[2];
        }
        return Fmath.Sigmoid(total);
    }

    /// <summary>What the question asks for: the value of the last starred token, or 0 if a wipe came after it.</summary>
    public static int RecallTarget(List<Token> tokens)
    {
        int target = 0;
        foreach (Token token in tokens)
        {
            if (token.Star)
            {
                target = token.Value;
            }
            if (token.Wipe)
            {
                target = 0;
            }
        }
        return target;
    }

    /// <summary>
    /// Causal attention from position upto over every position up to it: the score of a starred token is
    /// starScore, of any other 0; the answer is the softmax-weighted sum of the values.
    /// </summary>
    public static double Attend(List<Token> tokens, int upto, double starScore)
    {
        double top = 0.0;
        for (int i = 0; i <= upto; i++)
        {
            if (tokens[i].Star)
            {
                top = starScore;
            }
        }
        double total = 0.0;
        double mixed = 0.0;
        for (int i = 0; i <= upto; i++)
        {
            double weight = Fmath.Exp((tokens[i].Star ? starScore : 0.0) - top);
            total += weight;
            mixed += weight * tokens[i].Value;
        }
        return mixed / total;
    }

    /// <summary>
    /// Fixed channels, each h = a*h + b*u with constant a and b, and optionally one selective channel whose
    /// a and b are gates computed from each token. The input u of every channel is the value of a starred token
    /// and 0 for any other: the projection that a real layer would learn, set by hand here.
    /// </summary>
    public sealed class StateSpace
    {
        private readonly double[] _decays;
        private readonly bool _selective;
        private readonly double[] _keep;
        private readonly double[] _write;
        private string _keepMark = "idle"; // the marks the selective channel's gates show
        private string _writeMark = "idle";

        public List<string> Names { get; }
        public TracedGrid Table { get; }
        public double[] H { get; }

        public StateSpace(Tracer t, double[] decays, bool selective, double[] keep, double[] write)
        {
            (_decays, _selective, _keep, _write) = (decays, selective, keep, write);
            Names = decays.Select(a => "a=" + Decimal(a)).ToList();
            if (selective)
            {
                Names.Add("selective");
            }
            Table = t.Table("state", Names, ["keep a", "write b", "h"]);
            H = new double[Names.Count];
            for (int c = 0; c < decays.Length; c++)
            {
                Table.SetReal(c, Keep, decays[c]);
                Table.SetReal(c, Write, 1.0);
                Table.SetReal(c, State, 0.0);
            }
            if (selective)
            {
                Table.SetReal(decays.Length, State, 0.0);
            }
        }

        /// <summary>Update every channel with one token.</summary>
        public void Step(Token token)
        {
            double u = token.Star ? token.Value : 0.0;
            for (int c = 0; c < _decays.Length; c++)
            {
                H[c] = _decays[c] * H[c] + u;
                Table.SetReal(c, State, H[c]);
            }
            if (_selective)
            {
                int c = _decays.Length;
                double a = Gate(_keep, token);
                double b = Gate(_write, token);
                H[c] = a * H[c] + b * token.Value;
                Table.SetReal(c, Keep, a);
                Table.SetReal(c, Write, b);
                Table.SetReal(c, State, H[c]);
                string keepMark = a < 0.5 ? "rejected" : "idle"; // a closed keep gate forgets
                string writeMark = b > 0.5 ? "active" : "idle"; // an open write gate stores the token
                if (keepMark != _keepMark)
                {
                    Table.Mark(c, Keep, keepMark);
                    _keepMark = keepMark;
                }
                if (writeMark != _writeMark)
                {
                    Table.Mark(c, Write, writeMark);
                    _writeMark = writeMark;
                }
            }
        }
    }

    private static double[] DoublesOf(JsonElement list) => list.EnumerateArray().Select(x => x.GetDouble()).ToArray();

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "Marked to remember");
        t.Legend("rejected", "Wipe / forget");
        t.Legend("active", "Write");
        List<Token> tokens = input.GetProperty("tokens").GetString()!
            .Split(' ', StringSplitOptions.RemoveEmptyEntries).Select(word => new Token(word)).ToList();
        int n = tokens.Count;
        TracedArray strip = t.LabelledArray("tokens", tokens.Select(token => token.Value), tokens.Select(token => token.Text).ToList());
        for (int i = 0; i < n; i++)
        {
            if (tokens[i].Star)
            {
                strip.Mark(i, "target");
            }
            if (tokens[i].Wipe)
            {
                strip.Mark(i, "rejected");
            }
        }
        var model = new StateSpace(t, DoublesOf(input.GetProperty("decays")), input.GetProperty("selective").GetBoolean(),
            DoublesOf(input.GetProperty("keep_gate")), DoublesOf(input.GetProperty("write_gate")));
        List<string> names = model.Names;
        TracedPlot memory = t.Plot("memory", names, "token", "state h");
        TracedPlot? cost = null;
        if (input.GetProperty("show_cost").GetBoolean())
        {
            cost = t.Plot("work per token", ["state", "attention"], "token", "multiply-adds");
        }
        int stateWork = 2 * names.Count; // each channel: one multiply for a*h, one for b*u
        for (int i = 0; i < n; i++)
        {
            Token token = tokens[i];
            strip.Pointer("t", i);
            if (token.Query)
            {
                break;
            }
            model.Step(token);
            for (int c = 0; c < names.Count; c++)
            {
                memory.Add(names[c], i + 1, model.H[c]);
            }
            if (token.Star || token.Wipe)
            {
                memory.Reference("to recall", token.Value);
            }
            if (cost is not null)
            {
                cost.Add("state", i + 1, stateWork);
                cost.Add("attention", i + 1, 2 * (i + 1)); // a score and a weighted value for every token so far
            }
        }
        int end = tokens[n - 1].Query ? n - 1 : n;
        strip.Pointer("t", -1);
        int expected = RecallTarget(tokens);
        for (int c = 0; c < names.Count; c++)
        {
            double answer = model.H[c];
            bool right = Math.Abs(answer - expected) < 0.5;
            model.Table.Mark(c, State, right ? "done" : "rejected");
            t.Note($"{names[c]} answers {Decimal(answer)}: {(right ? "right" : "wrong")}, the value to recall is {expected}");
        }
        if (input.GetProperty("attention").GetBoolean())
        {
            double answer = Attend(tokens, end - 1, input.GetProperty("star_score").GetDouble());
            bool right = Math.Abs(answer - expected) < 0.5;
            t.Note($"Attention over all {end} tokens answers {Decimal(answer)}: {(right ? "right" : "wrong")}. "
                + $"It kept {end} keys and values; the state kept {names.Count} number(s)");
        }
    }
}

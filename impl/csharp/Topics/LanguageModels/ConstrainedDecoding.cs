// Constrained decoding: before every choice, a state machine for the wanted format masks the tokens that would break it, so the output always parses.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class ConstrainedDecoding
{
    public const string End = "<end>"; // the token that stops decoding

    /// <summary>Does the token belong to the kind an arrow asks for? A kind is "string", "number" or one exact token.</summary>
    public static bool Fits(string kind, string token)
    {
        if (kind == "string")
        {
            return token[0] == '"';
        }
        if (kind == "number")
        {
            return token[0] == '-' || ('0' <= token[0] && token[0] <= '9');
        }
        return token == kind;
    }

    /// <summary>A finite automaton for one output format. Each arrow accepts one kind of token; state 0 is the start.</summary>
    public sealed class Machine
    {
        private readonly List<List<(int Target, string Kind)>> _arrows = []; // (target, kind) by state

        public Machine(TracedGraph graph, List<string> kinds, int accept)
        {
            (Graph, Accept) = (graph, accept);
            for (int state = 0; state < graph.Size; state++)
            {
                _arrows.Add([]);
            }
            for (int e = 0; e < graph.Edges.Count; e++)
            {
                var (u, v, _) = graph.Edges[e];
                _arrows[u].Add((v, kinds[e]));
                graph.LabelEdge(u, v, kinds[e]);
            }
        }

        public TracedGraph Graph { get; }

        public int Accept { get; }

        /// <summary>The state reached by reading `token` in `state`, or -1 if no arrow accepts it.</summary>
        public int Step(int state, string token)
        {
            foreach (var (target, kind) in _arrows[state])
            {
                if (Fits(kind, token))
                {
                    return target;
                }
            }
            return -1;
        }
    }

    /// <summary>The allowed token with the highest score in this step's row; the earliest of several equal. -1 if none.</summary>
    public static int Highest(TracedGrid scores, int step, bool[] allowed)
    {
        int best = -1;
        for (int c = 0; c < scores.Cols; c++)
        {
            if (allowed[c] && (best < 0 || scores.RealValue(step, c) > scores.RealValue(step, best)))
            {
                best = c;
            }
        }
        return best;
    }

    /// <summary>Take the top-scoring token at every step, whatever it is, until End or the last step.</summary>
    public static List<string> DecodeFreely(TracedGrid scores, List<string> tokens, TracedSymbolStack output)
    {
        var chosen = new List<string>();
        bool[] everything = Enumerable.Repeat(true, tokens.Count).ToArray();
        for (int step = 0; step < scores.Rows; step++)
        {
            int best = Highest(scores, step, everything);
            scores.Mark(step, best, "pivot");
            output.Push(tokens[best]);
            if (tokens[best] == End)
            {
                break;
            }
            chosen.Add(tokens[best]);
        }
        return chosen;
    }

    /// <summary>Run the machine over finished text: it parses if every token has an arrow and the walk ends in the accepting state.</summary>
    public static bool Parses(Machine machine, List<string> text, Tracer t)
    {
        TracedGraph graph = machine.Graph;
        int state = 0;
        for (int i = 0; i <= text.Count; i++)
        {
            string token = i < text.Count ? text[i] : End;
            int target = machine.Step(state, token);
            if (target < 0)
            {
                graph.MarkNode(state, "rejected");
                if (i < text.Count)
                {
                    t.Note($"Token {i + 1} is {token}, which no arrow out of state {graph.Label(state)} accepts: the text does not parse");
                }
                else
                {
                    t.Note($"The text stops in state {graph.Label(state)}, before the format is complete: it does not parse");
                }
                return false;
            }
            graph.MarkNode(state, "visited");
            state = target;
        }
        if (state != machine.Accept)
        {
            graph.MarkNode(state, "rejected");
            t.Note($"The text stops in state {graph.Label(state)}, before the format is complete: it does not parse");
            return false;
        }
        graph.MarkNode(state, "done");
        return true;
    }

    /// <summary>
    /// At every step mask the tokens the machine has no arrow for, then take the top-scoring token that is left.
    /// Returns the text, or null if the steps ran out before the accepting state was reached.
    /// </summary>
    public static List<string>? DecodeConstrained(TracedGrid scores, List<string> tokens, Machine machine,
        TracedSymbolStack output, Tracer t)
    {
        TracedGraph graph = machine.Graph;
        var chosen = new List<string>();
        int state = 0;
        graph.MarkNode(state, "active");
        for (int step = 0; step < scores.Rows; step++)
        {
            bool[] allowed = tokens.Select(token => machine.Step(state, token) >= 0).ToArray();
            for (int c = 0; c < tokens.Count; c++)
            {
                if (!allowed[c])
                {
                    scores.Mark(step, c, "rejected");
                }
            }
            int best = Highest(scores, step, allowed);
            if (best < 0)
            {
                t.Note($"No token in the vocabulary fits state {graph.Label(state)}: decoding is stuck");
                return null;
            }
            scores.Mark(step, best, "path");
            output.Push(tokens[best]);
            int target = machine.Step(state, tokens[best]);
            graph.MarkEdge(state, target, "path");
            if (target != state)
            {
                graph.MarkNode(state, "visited");
            }
            if (tokens[best] != End)
            {
                chosen.Add(tokens[best]);
            }
            state = target;
            if (state == machine.Accept)
            {
                graph.MarkNode(state, "done");
                return chosen;
            }
            graph.MarkNode(state, "active");
        }
        t.Note($"The steps ran out in state {graph.Label(state)}: a mask cannot finish a text that is cut short");
        return null;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("pivot", "Unconstrained choice");
        t.Legend("rejected", "Not allowed here");
        t.Legend("path", "Constrained choice");
        t.Legend("active", "Current state");
        t.Legend("visited", "State passed");
        t.Legend("done", "Accepted");
        TracedGrid scores = t.Grid("scores", input.GetProperty("scores"));
        List<string> tokens =
            input.GetProperty("scores").GetProperty("col_labels").EnumerateArray().Select(label => label.GetString()!).ToList();
        List<string> kinds = input.GetProperty("kinds").EnumerateArray().Select(kind => kind.GetString()!).ToList();
        var machine = new Machine(t.Graph("machine", input.GetProperty("machine")), kinds, input.GetProperty("accept").GetInt32());

        List<string> text = DecodeFreely(scores, tokens, t.SymbolStack("unconstrained output"));
        if (Parses(machine, text, t))
        {
            t.Note("The unconstrained text " + string.Concat(text) + " happens to parse: nothing guaranteed it");
        }

        List<string>? masked = DecodeConstrained(scores, tokens, machine, t.SymbolStack("constrained output"), t);
        if (masked != null)
        {
            t.Note("The constrained text " + string.Concat(masked) + " parses: every token followed an arrow of the machine");
        }
    }
}

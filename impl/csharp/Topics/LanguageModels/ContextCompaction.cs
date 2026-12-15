// Context compaction: a conversation fills a context window one turn at a time. Nothing is done
// until the window overflows and the oldest turns fall out; or, past a threshold, the old turns are
// replaced by a short summary; or only the stale tool results are cleared (context editing).
//
// No language model runs here. The summary is a stand-in: ScriptedSummary keeps the turns the
// script flags as decisions, one short line each, and forgets the rest.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class ContextCompaction
{
    /// <summary>One turn of the script. Decision is the text of the decision it records, or null.</summary>
    public sealed record Turn(string Kind, int Tokens, string? Decision);

    /// <summary>Stand-in for a model writing a summary: one line of lineTokens tokens per decision kept.</summary>
    private static int ScriptedSummary(List<int> decisions, int lineTokens) => lineTokens * decisions.Count;

    /// <summary>What the model would be sent: one slot per turn, holding the tokens that turn still costs.</summary>
    public sealed class Context
    {
        private readonly Tracer _t;
        private readonly int _keepRecent; // the newest turns are never compacted
        private readonly int _lineTokens;
        private readonly int _placeholder; // what a cleared tool result still costs
        private readonly TracedArray _slots;
        private readonly List<int>[] _remembers; // the decisions each slot still carries
        private int _oldest; // every slot before this one is empty
        private int _folded = -1; // the last slot a summary has replaced

        public List<Turn> Turns { get; } = [];
        public int Window { get; } // the most tokens the model can be sent
        public int Threshold { get; } // compact when the context passes this
        public int[] Held { get; } // tokens each slot holds now
        public int Total { get; private set; }
        public int Lost { get; private set; } // decisions no longer anywhere in the context

        public Context(JsonElement input, Tracer t)
        {
            _t = t;
            foreach (JsonElement item in input.GetProperty("turns").EnumerateArray())
            {
                string? decision = item.TryGetProperty("decision", out JsonElement text) ? text.GetString() : null;
                Turns.Add(new Turn(item.GetProperty("kind").GetString()!, item.GetProperty("tokens").GetInt32(), decision));
            }
            Window = input.GetProperty("window").GetInt32();
            Threshold = input.GetProperty("threshold").GetInt32();
            _keepRecent = input.GetProperty("keep_recent").GetInt32();
            _lineTokens = input.GetProperty("summary_line_tokens").GetInt32();
            _placeholder = input.GetProperty("placeholder_tokens").GetInt32();
            int n = Turns.Count;
            _slots = t.Array("context", new int[n]);
            _slots.Extent(0, n);
            Held = new int[n];
            _remembers = new List<int>[n];
            for (int i = 0; i < n; i++)
            {
                _remembers[i] = [];
            }
        }

        /// <summary>Turn i joins the context.</summary>
        public void Add(int i)
        {
            Turn turn = Turns[i];
            Held[i] = turn.Tokens;
            Total += turn.Tokens;
            _slots.Set(i, turn.Tokens);
            if (turn.Decision != null)
            {
                _remembers[i] = [i];
                _slots.Mark(i, "done");
            }
            else if (turn.Kind == "tool")
            {
                _slots.Mark(i, "visited");
            }
        }

        /// <summary>Cut slot j down to keep tokens.</summary>
        private void Empty(int j, int keep)
        {
            Total -= Held[j] - keep;
            Held[j] = keep;
            _slots.Set(j, keep);
            _slots.Mark(j, "rejected");
        }

        /// <summary>The decisions slot j carried are gone from the context.</summary>
        private void Forget(int j)
        {
            foreach (int d in _remembers[j])
            {
                Lost++;
                _t.Note($"Lost with turn {d}: \"{Turns[d].Decision}\"");
            }
            _remembers[j] = [];
        }

        /// <summary>Replace everything older than the last keepRecent turns by one summary block.</summary>
        public bool Summarise(int i)
        {
            int cut = i - _keepRecent; // the last slot to fold into the summary
            if (cut <= _folded)
            {
                return false;
            }
            int before = Total;
            var decisions = new List<int>();
            for (int j = _oldest; j <= cut; j++)
            {
                decisions.AddRange(_remembers[j]);
                _remembers[j] = [];
                if (Held[j] > 0)
                {
                    Empty(j, 0);
                }
            }
            int size = ScriptedSummary(decisions, _lineTokens);
            if (size > 0)
            {
                Held[cut] = size;
                Total += size;
                _remembers[cut] = decisions;
                _slots.Set(cut, size);
                _slots.Mark(cut, "target");
            }
            _oldest = cut;
            _folded = cut;
            _t.Note($"Over the threshold at {before} tokens: everything up to turn {cut} is replaced by a "
                + $"summary block of {size} tokens. Context is now {Total}");
            return true;
        }

        /// <summary>Context editing: cut every tool result older than the last keepRecent turns down to a placeholder.</summary>
        public bool ClearToolResults(int i)
        {
            int before = Total;
            for (int j = _oldest; j <= i - _keepRecent; j++)
            {
                if (Turns[j].Kind == "tool" && Held[j] > _placeholder)
                {
                    Empty(j, _placeholder);
                    Forget(j);
                }
            }
            if (Total == before)
            {
                return false;
            }
            _t.Note($"Over the threshold at {before} tokens: old tool results are cleared, the conversation "
                + $"stays. Context is now {Total}");
            return true;
        }

        /// <summary>The window is full: the oldest slots fall out until the rest fits.</summary>
        public bool Truncate(int i)
        {
            if (Total <= Window)
            {
                return false;
            }
            int before = Total;
            while (Total > Window && _oldest < i)
            {
                if (Held[_oldest] > 0)
                {
                    Empty(_oldest, 0);
                }
                Forget(_oldest);
                _oldest++;
            }
            _t.Note($"{before} tokens do not fit the window of {Window}: the oldest turns are dropped. "
                + $"Context is now {Total}");
            return true;
        }
    }

    /// <summary>Play the scripted conversation through the context window with the input's strategy.</summary>
    public static Context Converse(JsonElement input, Tracer t)
    {
        string strategy = input.GetProperty("strategy").GetString()!;
        var context = new Context(input, t);
        string[] series = strategy == "none" ? ["context", "window"] : ["context", "threshold", "window"];
        TracedPlot chart = t.Plot("context size", series, "turn", "tokens");
        int decisions = 0;
        for (int i = 0; i < context.Turns.Count; i++)
        {
            context.Add(i);
            bool isDecision = context.Turns[i].Decision != null;
            if (isDecision)
            {
                decisions++;
            }
            chart.Add("context", i, context.Total);
            if (strategy != "none")
            {
                chart.Add("threshold", i, context.Threshold);
            }
            chart.Add("window", i, context.Window);
            bool changed = false;
            if (strategy == "summarise" && context.Total > context.Threshold)
            {
                changed = context.Summarise(i);
            }
            else if (strategy == "clear-tool-results" && context.Total > context.Threshold)
            {
                changed = context.ClearToolResults(i);
            }
            if (context.Truncate(i))
            {
                changed = true;
            }
            if (changed)
            {
                chart.Add("context", i + 0.5, context.Total);
            }
            t.Set("context tokens", context.Total);
            if (isDecision || changed)
            {
                t.Set("decisions kept", $"{decisions - context.Lost} of {decisions}");
            }
        }
        return context;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("visited", "Tool result");
        t.Legend("done", "Decision");
        t.Legend("target", "Summary");
        t.Legend("rejected", "Cleared or dropped");
        Converse(input, t);
    }
}

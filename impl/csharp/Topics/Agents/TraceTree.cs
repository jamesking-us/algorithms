// Traces and spans: a trace arrives as a flat list of span records, each naming its parent. Link the
// records into a tree, then walk it bottom-up: a span's time is its end minus its start, its self time is
// what is left once the stretches covered by its children are taken out, and its tokens add up over its
// subtree. The slowest path follows the longest child down from the root.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class TraceTree
{
    private const int Start = 0, End = 1, Time = 2, Self = 3, Tokens = 4, AllTokens = 5; // the columns of the table

    public sealed class Span(JsonElement record, int row, TracedNode view)
    {
        public int Id { get; } = record.GetProperty("id").GetInt32();
        public int ParentId { get; } = record.GetProperty("parent").GetInt32(); // 0 for a root
        public string Name { get; } = record.GetProperty("name").GetString()!;
        public int Start { get; } = record.GetProperty("start").GetInt32();
        public int End { get; } = record.GetProperty("end").GetInt32();
        public int Tokens { get; } = record.GetProperty("tokens").GetInt32();
        public int Row { get; } = row; // its row of the table
        public TracedNode View { get; } = view; // its node on screen
        public List<Span> Children { get; } = [];
        public bool Orphan { get; set; } // true if its parent is not in the trace
        public int Time { get; set; }
        public int SelfTime { get; set; }
        public int AllTokens { get; set; }
    }

    /// <summary>Make a span of each record and hang it under its parent. Return the roots, in input order:
    /// the spans with no parent, and the orphans whose parent is not in the trace.</summary>
    public static List<Span> Assemble(JsonElement records, TracedNodes nodes, TracedGrid table, Tracer t)
    {
        var spans = new List<Span>();
        var byId = new Dictionary<int, Span>();
        foreach (JsonElement record in records.EnumerateArray())
        {
            int row = spans.Count;
            var span = new Span(record, row,
                nodes.Create(record.GetProperty("id").GetInt32(), record.GetProperty("name").GetString()));
            table.Set(row, Start, span.Start);
            table.Set(row, End, span.End);
            table.Set(row, Tokens, span.Tokens);
            spans.Add(span);
            byId[span.Id] = span;
        }
        var roots = new List<Span>();
        foreach (Span span in spans)
        {
            if (span.ParentId == 0)
            {
                roots.Add(span);
            }
            else if (byId.TryGetValue(span.ParentId, out Span? parent))
            {
                parent.Children.Add(span);
            }
            else
            {
                span.Orphan = true;
                span.View.Mark("rejected");
                t.Note($"Span {span.Id} ({span.Name}) names parent {span.ParentId}, which is not in the trace: "
                    + "it is an orphan, kept as a root of its own");
                roots.Add(span);
            }
        }
        foreach (Span span in spans)
        {
            if (span.Children.Count > 0)
            {
                ByStart(span.Children);
                span.View.SetChildren(span.Children.Select(child => child.View));
            }
        }
        return roots;
    }

    /// <summary>Insertion sort by start time; spans that start together stay in input order.</summary>
    private static void ByStart(List<Span> children)
    {
        for (int i = 1; i < children.Count; i++)
        {
            Span span = children[i];
            int j = i;
            while (j > 0 && children[j - 1].Start > span.Start)
            {
                children[j] = children[j - 1];
                j--;
            }
            children[j] = span;
        }
    }

    /// <summary>Post-order: finish the children, then fill in this span's time, self time and subtree
    /// tokens.</summary>
    public static void Measure(Span span, TracedGrid table)
    {
        span.View.Mark("active");
        span.AllTokens = span.Tokens;
        int covered = 0; // how much of this span its children cover; they may overlap each other
        int reached = span.Start; // the children cover everything up to here, as far as they have been counted
        foreach (Span child in span.Children)
        {
            Measure(child, table);
            span.AllTokens += child.AllTokens;
            int begin = Math.Max(child.Start, reached);
            int finish = Math.Min(child.End, span.End);
            if (finish > begin)
            {
                covered += finish - begin;
                reached = finish;
            }
        }
        span.Time = span.End - span.Start;
        span.SelfTime = span.Time - covered;
        table.Set(span.Row, Time, span.Time);
        table.Set(span.Row, Self, span.SelfTime);
        table.Set(span.Row, AllTokens, span.AllTokens);
        span.View.Note($"{span.Time} ms");
        span.View.Mark(span.Orphan ? "rejected" : "visited");
    }

    /// <summary>From the root, step into the longest child, until a span spends more time in itself than
    /// in any one child. Return the spans on the path.</summary>
    public static List<Span> SlowestPath(Span root, TracedGrid table)
    {
        var path = new List<Span>();
        Span span = root;
        while (true)
        {
            path.Add(span);
            span.View.Mark("path");
            Span? longest = null;
            foreach (Span child in span.Children)
            {
                if (longest is null || child.Time > longest.Time)
                {
                    longest = child;
                }
            }
            if (longest is null || longest.Time < span.SelfTime)
            {
                table.Mark(span.Row, Self, "path");
                return path;
            }
            span = longest;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("rejected", "Orphan");
        t.Legend("path", "Slowest path");
        JsonElement records = input.GetProperty("spans");
        TracedNodes nodes = t.Nodes("trace", "tree");
        TracedGrid table = t.Table("spans",
            records.EnumerateArray().Select(r => $"{r.GetProperty("id").GetInt32()} {r.GetProperty("name").GetString()}").ToList(),
            ["start", "end", "time", "self time", "tokens", "all tokens"]);
        List<Span> roots = Assemble(records, nodes, table, t);
        if (roots.Count == 0)
        {
            t.Note("No span is a root: the parent links run in a circle");
            return;
        }
        foreach (Span root in roots)
        {
            Measure(root, table);
        }
        Span main = roots[0];
        Span last = SlowestPath(main, table)[^1];
        t.Note($"The run took {main.Time} ms and {main.AllTokens} tokens. The slowest path ends at span {last.Id} "
            + $"({last.Name}), with {last.SelfTime} ms of its own");
    }
}

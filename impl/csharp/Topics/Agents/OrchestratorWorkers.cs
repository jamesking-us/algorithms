// Orchestrator and workers: a lead agent splits a task into subtasks and hands each to a worker. A
// worker reads its material in a context of its own and sends back only a short summary, so the lead's
// context grows by the summaries and not by the reading. Beside them, one agent that does all the
// reading itself. Nothing here calls a model: the plan and every size, in tokens, come from the input.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class OrchestratorWorkers
{
    private const int Lead = 0; // node 0 of the graph and row 0 of the table; worker w is node w and row w
    private const int Tokens = 0; // the only column of the table

    /// <summary>What one worker is given: the tokens in the lead's brief, in each document it must read, and
    /// in the summary it sends back.</summary>
    public sealed record Subtask(int Brief, IReadOnlyList<int> Documents, int Summary);

    /// <summary>The context size of every agent, and whether it has outgrown the context window.</summary>
    private sealed class Contexts(TracedGrid table, int window)
    {
        public int[] Size { get; } = new int[table.Rows];

        /// <summary>Add tokens to one agent's context.</summary>
        public void Grow(int row, int tokens)
        {
            Size[row] += tokens;
            table.Set(row, Tokens, Size[row]);
            if (Size[row] > window && Size[row] - tokens <= window)
            {
                table.Mark(row, Tokens, "rejected"); // it no longer fits in the window
            }
        }
    }

    /// <summary>Run the lead and its workers, and the solo agent beside them. Subtask w - 1 goes to worker w.
    /// Every worker starts with overhead tokens of instructions. Return the final context sizes: the lead,
    /// each worker, then the solo agent.</summary>
    public static int[] Orchestrate(TracedGraph g, TracedGrid table, Tracer t, int task, int window, int overhead,
        IReadOnlyList<Subtask> subtasks, int answer)
    {
        int m = subtasks.Count;
        int solo = m + 1; // the row of the agent that works alone
        var contexts = new Contexts(table, window);
        t.Set("context window", window);
        g.MarkNode(Lead, "active");
        contexts.Grow(Lead, task);
        contexts.Grow(solo, task);
        for (int w = 1; w <= m; w++)
        {
            Subtask subtask = subtasks[w - 1];
            contexts.Grow(Lead, subtask.Brief); // what the lead writes stays in its own context
            g.LabelEdge(Lead, w, $"brief {subtask.Brief}");
            g.MarkNode(w, "active");
            contexts.Grow(w, overhead + subtask.Brief);
            foreach (int document in subtask.Documents)
            {
                contexts.Grow(w, document); // the reading lands in the worker's context only
                contexts.Grow(solo, document);
            }
            contexts.Grow(w, subtask.Summary);
            g.LabelEdge(Lead, w, $"summary {subtask.Summary}");
            contexts.Grow(Lead, subtask.Summary); // all the lead ever sees of the reading
            if (contexts.Size[w] > window)
            {
                g.MarkNode(w, "rejected");
                t.Note($"{g.Label(w)} needs {contexts.Size[w]} tokens, more than the window of {window}: this subtask is too big for one worker and should be split again");
            }
            else
            {
                g.MarkNode(w, "done");
            }
        }
        contexts.Grow(Lead, answer);
        contexts.Grow(solo, answer);
        g.MarkNode(Lead, contexts.Size[Lead] > window ? "rejected" : "done");
        return contexts.Size;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Working");
        t.Legend("done", "Finished");
        t.Legend("rejected", "Over the window");
        TracedGraph g = t.Graph("team", input.GetProperty("graph"));
        TracedGrid table = t.Table("context", [.. Enumerable.Range(0, g.Size).Select(g.Label), "solo agent"], ["tokens"]);
        var subtasks = input.GetProperty("subtasks").EnumerateArray().Select(subtask => new Subtask(
            subtask.GetProperty("brief").GetInt32(),
            subtask.GetProperty("documents").EnumerateArray().Select(d => d.GetInt32()).ToList(),
            subtask.GetProperty("summary").GetInt32())).ToList();
        int window = input.GetProperty("window").GetInt32();
        int[] sizes = Orchestrate(g, table, t, input.GetProperty("task").GetInt32(), window,
            input.GetProperty("overhead").GetInt32(), subtasks, input.GetProperty("answer").GetInt32());
        int lead = sizes[Lead];
        int solo = sizes[^1];
        int total = sizes.Take(sizes.Length - 1).Sum();
        string verdict = lead > window ? $"both are over the window of {window}"
            : solo > window ? $"only the lead fits the window of {window}"
            : $"both fit the window of {window}";
        t.Note($"The lead ends with {lead} tokens in its context, and one agent doing all the reading itself with {solo}: {verdict}");
        t.Note($"Isolation is not free: the lead and its workers held {total} tokens between them, the solo agent {solo}");
    }
}

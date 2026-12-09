// Vector clocks: every process keeps one counter per process. It ticks its own entry at each of its
// events, stamps the whole vector on every message, and on receiving a message takes the larger of
// each pair of entries before ticking. Comparing two events' vectors entry by entry then tells
// exactly whether one happened before the other or the two are concurrent.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class VectorClocks
{
    /// <summary>An event: "local" at a process, "send" from a process to Other, or "receive" of message Other.</summary>
    public record Event(string Kind, int Process, int Other);

    /// <summary>Events are named a, b, c, ... in the order they happen.</summary>
    private static string Name(int k) => ((char)('a' + k)).ToString();

    /// <summary>Run the events in order and return the table of each event's vector. Messages are numbered
    /// from 0 in the order they were sent. Time runs to the right on the timeline; each process is a line,
    /// the first at the top.</summary>
    public static TracedGrid Stamp(IReadOnlyList<string> processes, IReadOnlyList<Event> events, TracedPlane timeline, Tracer t)
    {
        int p = processes.Count;
        int n = events.Count;
        var messageNames = new List<string>();
        foreach (Event e in events)
        {
            if (e.Kind == "send")
            {
                messageNames.Add($"m{messageNames.Count + 1} {processes[e.Process]} to {processes[e.Other]}");
            }
        }
        var eventNames = Enumerable.Range(0, n).Select(k => $"{Name(k)} at {processes[events[k].Process]}").ToList();
        TracedGrid clocks = t.Table("clocks", processes, processes); // row q is process q's vector
        TracedGrid messages = t.Table("messages", messageNames, processes);
        TracedGrid vectors = t.Table("vectors", eventNames, processes);
        for (int q = 0; q < p; q++)
        {
            for (int r = 0; r < p; r++)
            {
                clocks.Set(q, r, 0);
            }
            timeline.Add(0, p - q, processes[q], "diamond");
            timeline.Extend(processes[q], 0, p - q);
        }

        var sentBy = new List<int>(); // the event that sent each message
        for (int k = 0; k < n; k++)
        {
            string kind = events[k].Kind;
            int q = events[k].Process;
            if (kind == "receive")
            {
                int m = events[k].Other;
                for (int r = 0; r < p; r++)
                {
                    int stamp = messages.Get(m, r);
                    int mine = clocks.Get(q, r);
                    if (stamp > mine)
                    {
                        clocks.Set(q, r, stamp); // learn what the sender knew
                    }
                }
                for (int r = 0; r < p; r++)
                {
                    messages.Mark(m, r, "done");
                }
            }
            int own = clocks.Get(q, q);
            clocks.Set(q, q, own + 1); // every event ticks the process's own entry
            for (int r = 0; r < p; r++)
            {
                vectors.Set(k, r, clocks.Value(q, r));
            }
            timeline.Extend(processes[q], k + 1, p - q);
            timeline.Add(k + 1, p - q, Name(k));
            if (kind == "send")
            {
                int m = sentBy.Count;
                sentBy.Add(k);
                for (int r = 0; r < p; r++)
                {
                    messages.Set(m, r, clocks.Value(q, r)); // the message carries the whole vector
                }
                for (int r = 0; r < p; r++)
                {
                    messages.Mark(m, r, "frontier");
                }
            }
            else if (kind == "receive")
            {
                int m = events[k].Other;
                int sender = events[sentBy[m]].Process;
                timeline.Path($"m{m + 1}", [(sentBy[m] + 1, p - sender), (k + 1, p - q)], state: "path");
            }
        }
        for (int q = 0; q < p; q++)
        {
            timeline.Extend(processes[q], n + 1, p - q);
        }
        return vectors;
    }

    /// <summary>Compare the vectors of events a and b entry by entry. Return -1 if a happened before b,
    /// 1 if b happened before a, and 0 if they are concurrent (or the same event).</summary>
    private static int Compare(TracedGrid vectors, TracedPlane timeline, int p, int a, int b, Tracer t)
    {
        timeline.MarkAll([p + a, p + b], "active");
        int smaller = 0; // entries where a's vector is smaller
        int larger = 0; // entries where a's vector is larger
        for (int r = 0; r < p; r++)
        {
            int va = vectors.Get(a, r);
            int vb = vectors.Get(b, r);
            vectors.Mark(b, r, "active");
            if (va < vb)
            {
                smaller++;
                vectors.Mark(a, r, "target");
            }
            else if (va > vb)
            {
                larger++;
                vectors.Mark(a, r, "rejected");
            }
            else
            {
                vectors.Mark(a, r, "pivot");
            }
        }
        int result;
        if (smaller > 0 && larger == 0)
        {
            t.Note($"No entry of {Name(a)} is larger and at least one is smaller: {Name(a)} happened before {Name(b)}");
            result = -1;
        }
        else if (larger > 0 && smaller == 0)
        {
            t.Note($"No entry of {Name(a)} is smaller and at least one is larger: {Name(b)} happened before {Name(a)}");
            result = 1;
        }
        else
        {
            t.Note($"{Name(a)} is smaller in one entry and larger in another: {Name(a)} and {Name(b)} are concurrent");
            result = 0;
        }
        for (int r = 0; r < p; r++)
        {
            vectors.Mark(a, r, "idle");
            vectors.Mark(b, r, "idle");
        }
        timeline.MarkAll([p + a, p + b], "idle");
        return result;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "In flight");
        t.Legend("done", "Delivered");
        t.Legend("path", "Message");
        t.Legend("active", "Compared");
        t.Legend("target", "Smaller");
        t.Legend("rejected", "Larger");
        t.Legend("pivot", "Equal");
        var processes = input.GetProperty("processes").EnumerateArray().Select(x => x.GetString()!).ToList();
        var events = input.GetProperty("events").EnumerateArray()
            .Select(e => new Event(e[0].GetString()!, e[1].GetInt32(), e.GetArrayLength() > 2 ? e[2].GetInt32() : -1))
            .ToList();
        int p = processes.Count;
        TracedPlane timeline = t.Plane("timeline", JsonSerializer.SerializeToElement(
            new { x_min = 0, x_max = events.Count + 1, y_min = 0, y_max = p + 1, x_label = "time" }));
        TracedGrid vectors = Stamp(processes, events, timeline, t);
        foreach (JsonElement query in input.GetProperty("queries").EnumerateArray())
        {
            Compare(vectors, timeline, p, query[0].GetInt32(), query[1].GetInt32(), t);
        }
    }
}

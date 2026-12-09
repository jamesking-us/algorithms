// Lamport clocks: every process keeps a counter. It ticks the counter at each of its events, stamps
// the counter on every message it sends, and on receiving a message sets the counter past both its
// own value and the stamp. If one event happened before another, its clock is smaller; the converse
// does not hold, and the queries at the end show why.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class LamportClocks
{
    private const int Clock = 0; // the column of the clocks table
    private const int Stamp = 0; // the column of the messages table

    /// <summary>An event: "local" at a process, "send" from a process to Other, or "receive" of message Other.</summary>
    public record Event(string Kind, int Process, int Other);

    /// <summary>Events are named a, b, c, ... in the order they happen.</summary>
    private static string Name(int k) => ((char)('a' + k)).ToString();

    /// <summary>Run the events in order and return the clock value of each. Messages are numbered from 0
    /// in the order they were sent. Time runs to the right on the timeline; each process is a line, the
    /// first at the top. Point q is the name of process q, and point p + k is event k.</summary>
    public static int[] Lamport(IReadOnlyList<string> processes, IReadOnlyList<Event> events, TracedPlane timeline, Tracer t)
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
        TracedGrid clocks = t.Table("clocks", processes, ["clock"]);
        TracedGrid messages = t.Table("messages", messageNames, ["stamp"]);
        for (int q = 0; q < p; q++)
        {
            clocks.Set(q, Clock, 0);
            timeline.Add(0, p - q, processes[q], "diamond");
            timeline.Extend(processes[q], 0, p - q);
        }

        int[] clockOf = new int[n];
        var sentBy = new List<int>(); // the event that sent each message
        for (int k = 0; k < n; k++)
        {
            string kind = events[k].Kind;
            int q = events[k].Process;
            int clock;
            if (kind == "receive")
            {
                int m = events[k].Other;
                int stamp = messages.Get(m, Stamp);
                int local = clocks.Get(q, Clock);
                clock = Math.Max(local, stamp) + 1; // jump past everything the sender had seen
            }
            else
            {
                clock = clocks.Get(q, Clock) + 1; // a local event or a send: just tick
            }
            clocks.Set(q, Clock, clock);
            clockOf[k] = clock;
            timeline.Extend(processes[q], k + 1, p - q);
            timeline.Add(k + 1, p - q, $"{Name(k)}:{clock}");
            if (kind == "send")
            {
                int m = sentBy.Count;
                sentBy.Add(k);
                messages.Set(m, Stamp, clock); // the message carries the sender's clock
                messages.Mark(m, Stamp, "frontier");
            }
            else if (kind == "receive")
            {
                int m = events[k].Other;
                int sender = events[sentBy[m]].Process;
                timeline.Path($"m{m + 1}", [(sentBy[m] + 1, p - sender), (k + 1, p - q)], state: "path");
                messages.Mark(m, Stamp, "done");
            }
        }
        for (int q = 0; q < p; q++)
        {
            timeline.Extend(processes[q], n + 1, p - q);
        }
        return clockOf;
    }

    /// <summary>The events that happened before event k, in order: those reached by walking back along
    /// each process's line and from every receive to its send.</summary>
    public static List<int> HappenedBefore(int p, IReadOnlyList<Event> events, int k)
    {
        int n = events.Count;
        var sentBy = new List<int>();
        int[] previous = new int[n]; // the event before on the same process
        int[] last = Enumerable.Repeat(-1, p).ToArray();
        for (int e = 0; e < n; e++)
        {
            if (events[e].Kind == "send") sentBy.Add(e);
            previous[e] = last[events[e].Process];
            last[events[e].Process] = e;
        }
        bool[] seen = new bool[n];
        var stack = new Stack<int>();
        stack.Push(k);
        while (stack.Count > 0)
        {
            int e = stack.Pop();
            var before = new List<int> { previous[e] };
            if (events[e].Kind == "receive") before.Add(sentBy[events[e].Other]);
            foreach (int b in before)
            {
                if (b >= 0 && !seen[b])
                {
                    seen[b] = true;
                    stack.Push(b);
                }
            }
        }
        return Enumerable.Range(0, n).Where(e => seen[e]).ToList();
    }

    /// <summary>Show everything that happened before event b, then say whether event a (earlier in the
    /// run) is among it. Return whether a happened before b.</summary>
    private static bool Compare(TracedPlane timeline, int p, IReadOnlyList<Event> events, int[] clockOf, int a, int b, Tracer t)
    {
        List<int> past = HappenedBefore(p, events, b);
        if (past.Count > 0)
        {
            timeline.MarkAll(past.Select(e => p + e), "visited");
        }
        timeline.Mark(p + b, "target");
        timeline.Mark(p + a, "pivot");
        bool before = past.Contains(a);
        int ca = clockOf[a];
        int cb = clockOf[b];
        if (before)
        {
            t.Note($"{Name(a)} happened before {Name(b)}, so its clock is smaller: {ca} < {cb}");
        }
        else if (ca < cb)
        {
            t.Note($"{Name(a)} and {Name(b)} are concurrent: no chain of messages joins them, yet {ca} < {cb}. " +
                   "A smaller clock does not mean happened before");
        }
        else
        {
            t.Note($"{Name(a)} and {Name(b)} are concurrent, and {ca} >= {cb} alone proves that " +
                   $"{Name(a)} did not happen before {Name(b)}");
        }
        var shown = new List<int>(past) { b };
        if (!before) shown.Add(a);
        shown.Sort();
        timeline.MarkAll(shown.Select(e => p + e), "idle");
        return before;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "In flight");
        t.Legend("done", "Delivered");
        t.Legend("path", "Message");
        t.Legend("visited", "Happened before");
        t.Legend("pivot", "First event");
        t.Legend("target", "Second event");
        var processes = input.GetProperty("processes").EnumerateArray().Select(x => x.GetString()!).ToList();
        var events = input.GetProperty("events").EnumerateArray()
            .Select(e => new Event(e[0].GetString()!, e[1].GetInt32(), e.GetArrayLength() > 2 ? e[2].GetInt32() : -1))
            .ToList();
        int p = processes.Count;
        TracedPlane timeline = t.Plane("timeline", JsonSerializer.SerializeToElement(
            new { x_min = 0, x_max = events.Count + 1, y_min = 0, y_max = p + 1, x_label = "time" }));
        int[] clockOf = Lamport(processes, events, timeline, t);
        foreach (JsonElement query in input.GetProperty("queries").EnumerateArray())
        {
            Compare(timeline, p, events, clockOf, query[0].GetInt32(), query[1].GetInt32(), t);
        }
    }
}

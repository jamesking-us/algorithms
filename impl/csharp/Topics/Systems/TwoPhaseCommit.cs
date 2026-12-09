// Two-phase commit: a coordinator makes every participant of a distributed transaction commit, or
// every one abort. In the first phase it asks each to prepare; a participant that can commit writes
// "prepared" to its log and votes yes, and from then on may not decide alone. In the second phase the
// coordinator commits if every vote was yes, aborts if any was no or never came, writes the decision
// to its own log, and tells everyone.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class TwoPhaseCommit
{
    private const int Coordinator = 0; // node 0 of the graph; the participants are nodes 1 .. n

    /// <summary>Append a record to a log, which is forced to disk before anything else happens.</summary>
    private static void Write(TracedText log, string record) => log.Append(log.Length == 0 ? record : " " + record);

    /// <summary>Run one transaction and return the outcome, "commit" or "abort". votes[p] is how participant
    /// p + 1 answers the prepare request: "yes", "no", or "silent" (it has crashed). crash is when the
    /// coordinator crashes: "none", "before-decision" or "after-decision"; it is down for downtime ticks.</summary>
    public static string Commit(TracedGraph g, IReadOnlyList<string> votes, int timeout, string crash, int downtime, Tracer t)
    {
        int n = g.Size - 1;
        var logs = Enumerable.Range(0, n + 1).Select(node => t.Text($"{g.Label(node)} log", "")).ToList();
        int time = 0;
        t.Set("time", time);

        // Phase 1: prepare. Every participant must say whether it can commit.
        Write(logs[Coordinator], "prepare");
        g.MarkNode(Coordinator, "active");
        for (int p = 1; p <= n; p++)
        {
            g.LabelEdge(Coordinator, p, "prepare");
        }
        time++;
        t.Set("time", time);
        for (int p = 1; p <= n; p++)
        {
            string vote = votes[p - 1];
            if (vote == "silent")
            {
                g.MarkNode(p, "pivot"); // crashed: the request is never answered
            }
            else if (vote == "yes")
            {
                Write(logs[p], "prepared"); // promise to commit if told to, even after a crash
                g.MarkNode(p, "frontier");
                g.LabelEdge(Coordinator, p, "yes");
            }
            else
            {
                Write(logs[p], "abort"); // a no vote may abort at once
                g.MarkNode(p, "rejected");
                g.LabelEdge(Coordinator, p, "no");
            }
        }

        time++;
        t.Set("time", time);
        bool allYes = true;
        for (int p = 1; p <= n; p++)
        {
            if (votes[p - 1] == "silent")
            {
                allYes = false;
            }
            else
            {
                g.Inspect(p, Coordinator);
                if (votes[p - 1] == "no")
                {
                    allYes = false;
                }
            }
        }
        var missing = Enumerable.Range(1, n).Where(p => votes[p - 1] == "silent").Select(g.Label).ToList();
        if (missing.Count > 0)
        {
            time += timeout - 1;
            t.Set("time", time);
            t.Note($"No vote from {string.Join(", ", missing)} after {timeout} ticks: the coordinator times out and aborts");
        }
        string decision = allYes ? "commit" : "abort";

        // Phase 2: the decision. Writing it to the coordinator's log is the point of no return.
        if (crash == "before-decision")
        {
            time = CoordinatorDown(g, votes, time, downtime, t);
            decision = "abort"; // nothing in the log: presume abort
            t.Note("The coordinator's log has no decision, so it aborts: no one can have committed yet");
        }
        Write(logs[Coordinator], decision);
        t.Note($"The coordinator logs {decision}: from now on the outcome is fixed, whatever fails");
        if (crash == "after-decision")
        {
            time = CoordinatorDown(g, votes, time, downtime, t);
            t.Note($"The coordinator's log says {decision}: it sends the decision again");
        }
        time++;
        t.Set("time", time);
        for (int p = 1; p <= n; p++)
        {
            if (votes[p - 1] == "silent")
            {
                continue; // it will ask the coordinator when it restarts
            }
            g.LabelEdge(Coordinator, p, decision);
            if (votes[p - 1] == "yes")
            {
                Write(logs[p], decision);
                g.MarkNode(p, decision == "commit" ? "done" : "rejected");
            }
        }

        time++;
        t.Set("time", time);
        for (int p = 1; p <= n; p++)
        {
            if (votes[p - 1] != "silent")
            {
                g.LabelEdge(Coordinator, p, "ack");
                g.Inspect(p, Coordinator);
            }
        }
        Write(logs[Coordinator], "end"); // every live participant knows: the record can be forgotten
        g.MarkNode(Coordinator, decision == "commit" ? "done" : "rejected");
        return decision;
    }

    /// <summary>The coordinator crashes and restarts downtime ticks later. Return the time it restarts.</summary>
    private static int CoordinatorDown(TracedGraph g, IReadOnlyList<string> votes, int time, int downtime, Tracer t)
    {
        g.MarkNode(Coordinator, "pivot");
        var waiting = Enumerable.Range(1, g.Size - 1).Where(p => votes[p - 1] == "yes").Select(g.Label).ToList();
        if (waiting.Count > 0)
        {
            t.Note($"The coordinator is down. {string.Join(", ", waiting)} voted yes, so they may neither commit nor abort " +
                   "on their own: they block, holding their locks");
        }
        time += downtime;
        t.Set("time", time);
        g.MarkNode(Coordinator, "active");
        return time;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Coordinating");
        t.Legend("frontier", "Prepared");
        t.Legend("done", "Committed");
        t.Legend("rejected", "Aborted");
        t.Legend("pivot", "Down");
        TracedGraph g = t.Graph("network", input.GetProperty("graph"));
        var votes = input.GetProperty("votes").EnumerateArray().Select(v => v.GetString()!).ToList();
        Commit(g, votes, input.GetProperty("timeout").GetInt32(), input.GetProperty("crash").GetString()!,
            input.GetProperty("downtime").GetInt32(), t);
    }
}

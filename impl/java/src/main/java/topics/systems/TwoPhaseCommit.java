// Two-phase commit: a coordinator makes every participant of a distributed transaction commit, or
// every one abort. In the first phase it asks each to prepare; a participant that can commit writes
// "prepared" to its log and votes yes, and from then on may not decide alone. In the second phase the
// coordinator commits if every vote was yes, aborts if any was no or never came, writes the decision
// to its own log, and tells everyone.
package topics.systems;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class TwoPhaseCommit {
    private TwoPhaseCommit() {}

    private static final int COORDINATOR = 0; // node 0 of the graph; the participants are nodes 1 .. n

    /** Append a record to a log, which is forced to disk before anything else happens. */
    private static void write(TracedText log, String record) {
        log.append(log.size() == 0 ? record : " " + record);
    }

    /**
     * Run one transaction and return the outcome, "commit" or "abort". votes[p] is how participant
     * p + 1 answers the prepare request: "yes", "no", or "silent" (it has crashed). crash is when the
     * coordinator crashes: "none", "before-decision" or "after-decision"; it is down for downtime ticks.
     */
    public static String twoPhaseCommit(TracedGraph g, List<String> votes, int timeout, String crash, int downtime, Tracer t) {
        int n = g.size() - 1;
        List<TracedText> logs = new ArrayList<>();
        for (int node = 0; node <= n; node++) {
            logs.add(t.text(g.label(node) + " log", ""));
        }
        int time = 0;
        t.set("time", time);

        // Phase 1: prepare. Every participant must say whether it can commit.
        write(logs.get(COORDINATOR), "prepare");
        g.markNode(COORDINATOR, "active");
        for (int p = 1; p <= n; p++) {
            g.labelEdge(COORDINATOR, p, "prepare");
        }
        time++;
        t.set("time", time);
        for (int p = 1; p <= n; p++) {
            String vote = votes.get(p - 1);
            if (vote.equals("silent")) {
                g.markNode(p, "pivot"); // crashed: the request is never answered
            } else if (vote.equals("yes")) {
                write(logs.get(p), "prepared"); // promise to commit if told to, even after a crash
                g.markNode(p, "frontier");
                g.labelEdge(COORDINATOR, p, "yes");
            } else {
                write(logs.get(p), "abort"); // a no vote may abort at once
                g.markNode(p, "rejected");
                g.labelEdge(COORDINATOR, p, "no");
            }
        }

        time++;
        t.set("time", time);
        boolean allYes = true;
        for (int p = 1; p <= n; p++) {
            if (votes.get(p - 1).equals("silent")) {
                allYes = false;
            } else {
                g.inspect(p, COORDINATOR);
                if (votes.get(p - 1).equals("no")) {
                    allYes = false;
                }
            }
        }
        List<String> missing = new ArrayList<>();
        for (int p = 1; p <= n; p++) {
            if (votes.get(p - 1).equals("silent")) {
                missing.add(g.label(p));
            }
        }
        if (!missing.isEmpty()) {
            time += timeout - 1;
            t.set("time", time);
            t.note("No vote from " + String.join(", ", missing) + " after " + timeout
                    + " ticks: the coordinator times out and aborts");
        }
        String decision = allYes ? "commit" : "abort";

        // Phase 2: the decision. Writing it to the coordinator's log is the point of no return.
        if (crash.equals("before-decision")) {
            time = coordinatorDown(g, votes, time, downtime, t);
            decision = "abort"; // nothing in the log: presume abort
            t.note("The coordinator's log has no decision, so it aborts: no one can have committed yet");
        }
        write(logs.get(COORDINATOR), decision);
        t.note("The coordinator logs " + decision + ": from now on the outcome is fixed, whatever fails");
        if (crash.equals("after-decision")) {
            time = coordinatorDown(g, votes, time, downtime, t);
            t.note("The coordinator's log says " + decision + ": it sends the decision again");
        }
        time++;
        t.set("time", time);
        for (int p = 1; p <= n; p++) {
            if (votes.get(p - 1).equals("silent")) {
                continue; // it will ask the coordinator when it restarts
            }
            g.labelEdge(COORDINATOR, p, decision);
            if (votes.get(p - 1).equals("yes")) {
                write(logs.get(p), decision);
                g.markNode(p, decision.equals("commit") ? "done" : "rejected");
            }
        }

        time++;
        t.set("time", time);
        for (int p = 1; p <= n; p++) {
            if (!votes.get(p - 1).equals("silent")) {
                g.labelEdge(COORDINATOR, p, "ack");
                g.inspect(p, COORDINATOR);
            }
        }
        write(logs.get(COORDINATOR), "end"); // every live participant knows: the record can be forgotten
        g.markNode(COORDINATOR, decision.equals("commit") ? "done" : "rejected");
        return decision;
    }

    /** The coordinator crashes and restarts downtime ticks later. Return the time it restarts. */
    private static int coordinatorDown(TracedGraph g, List<String> votes, int time, int downtime, Tracer t) {
        g.markNode(COORDINATOR, "pivot");
        List<String> waiting = new ArrayList<>();
        for (int p = 1; p < g.size(); p++) {
            if (votes.get(p - 1).equals("yes")) {
                waiting.add(g.label(p));
            }
        }
        if (!waiting.isEmpty()) {
            t.note("The coordinator is down. " + String.join(", ", waiting)
                    + " voted yes, so they may neither commit nor abort on their own: they block, holding their locks");
        }
        time += downtime;
        t.set("time", time);
        g.markNode(COORDINATOR, "active");
        return time;
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Coordinating");
        t.legend("frontier", "Prepared");
        t.legend("done", "Committed");
        t.legend("rejected", "Aborted");
        t.legend("pivot", "Down");
        TracedGraph g = t.graph("network", input.get("graph"));
        List<String> votes = new ArrayList<>();
        for (Json vote : input.get("votes").asList()) {
            votes.add(vote.asString());
        }
        twoPhaseCommit(g, votes, input.get("timeout").asInt(), input.get("crash").asString(), input.get("downtime").asInt(), t);
    }
}

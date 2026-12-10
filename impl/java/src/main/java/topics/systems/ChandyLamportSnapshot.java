// Chandy-Lamport snapshot: record a consistent global state of processes that keep passing messages
// over FIFO channels, without stopping them. The initiator records its own state and sends a marker on
// every outgoing channel. A process that receives its first marker records its state, sends markers on
// all its outgoing channels, and starts recording what arrives on its other incoming channels; each
// channel's recording stops when the marker comes down it. What a channel recorded is what was in
// flight across the cut.
package topics.systems;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.List;

public final class ChandyLamportSnapshot {
    private ChandyLamportSnapshot() {}

    private static final int MARKER = -1; // a message is a number of tokens, or the marker
    private static final int RECORDED = 0; // the column of the snapshot table

    public static final class Snapshot {
        private final TracedGraph g;
        private final Tracer t;
        private final int n;
        private final int[] tokens;
        private final List<TracedGraph.Edge> channels; // channel c runs from process u to process v
        private final List<ArrayDeque<Integer>> queue = new ArrayList<>(); // oldest message first
        private final boolean[] stateRecorded;
        private final boolean[] recording;
        private final TracedGrid snapshot;

        public Snapshot(TracedGraph g, Tracer t, int[] tokens) {
            this.g = g;
            this.t = t;
            this.n = g.size();
            this.tokens = tokens.clone();
            this.channels = g.edges();
            for (int c = 0; c < channels.size(); c++) {
                queue.add(new ArrayDeque<>());
            }
            stateRecorded = new boolean[n];
            recording = new boolean[channels.size()];
            List<String> rows = new ArrayList<>();
            for (int p = 0; p < n; p++) {
                rows.add(g.label(p));
            }
            for (TracedGraph.Edge c : channels) {
                rows.add(g.label(c.u()) + " to " + g.label(c.v()));
            }
            snapshot = t.table("snapshot", rows, List.of("recorded"));
            int total = 0;
            for (int p = 0; p < n; p++) {
                g.setValue(p, this.tokens[p]);
                total += this.tokens[p];
            }
            t.set("tokens", total);
        }

        public TracedGrid table() {
            return snapshot;
        }

        public boolean stateRecorded(int p) {
            return stateRecorded[p];
        }

        public int tokens(int p) {
            return tokens[p];
        }

        public int channel(int u, int v) {
            for (int c = 0; c < channels.size(); c++) {
                if (channels.get(c).u() == u && channels.get(c).v() == v) {
                    return c;
                }
            }
            return -1;
        }

        /** Label a channel with what is in it, the next message to arrive first; M is a marker. */
        private void show(int c) {
            TracedGraph.Edge ch = channels.get(c);
            if (queue.get(c).isEmpty()) {
                g.labelEdge(ch.u(), ch.v(), null);
                return;
            }
            List<String> parts = new ArrayList<>();
            for (int m : queue.get(c)) {
                parts.add(m == MARKER ? "M" : String.valueOf(m));
            }
            g.labelEdge(ch.u(), ch.v(), String.join(" ", parts));
        }

        private void send(int u, int v, int message) {
            int c = channel(u, v);
            queue.get(c).addLast(message);
            show(c);
        }

        /** Process p sends some of its tokens to q. */
        public void transfer(int p, int q, int amount) {
            tokens[p] -= amount;
            g.setValue(p, tokens[p]);
            send(p, q, amount);
        }

        /**
         * Process p records its own state, sends a marker on every outgoing channel and starts recording
         * every incoming channel except via, the one its first marker came down (-1 for the initiator).
         */
        public void recordState(int p, int via) {
            stateRecorded[p] = true;
            snapshot.set(p, RECORDED, tokens[p]);
            g.markNode(p, "done");
            for (TracedGraph.Edge c : channels) {
                if (c.u() == p) {
                    send(p, c.v(), MARKER);
                }
            }
            for (int c = 0; c < channels.size(); c++) {
                if (channels.get(c).v() == p && c != via) {
                    recording[c] = true;
                    snapshot.set(n + c, RECORDED, 0);
                    g.markEdge(channels.get(c).u(), channels.get(c).v(), "frontier");
                }
            }
        }

        /** The oldest message on channel c arrives. */
        public void receive(int c) {
            int u = channels.get(c).u();
            int v = channels.get(c).v();
            int message = queue.get(c).removeFirst();
            g.inspect(u, v);
            show(c);
            if (message == MARKER) {
                if (!stateRecorded[v]) {
                    t.note(g.label(v) + " gets its first marker, from " + g.label(u) + ": it records its " + tokens[v]
                            + " tokens, and the channel from " + g.label(u) + " as empty");
                    snapshot.set(n + c, RECORDED, 0);
                    finishChannel(c);
                    recordState(v, c);
                } else {
                    recording[c] = false;
                    finishChannel(c);
                }
                return;
            }
            tokens[v] += message;
            g.setValue(v, tokens[v]);
            if (recording[c]) { // sent before u recorded its state, received after v recorded its own
                int recorded = snapshot.get(n + c, RECORDED);
                snapshot.set(n + c, RECORDED, recorded + message);
                t.note("This message of " + message + " was in flight across the cut: it goes into the record of the"
                        + " channel from " + g.label(u) + " to " + g.label(v));
            }
        }

        private void finishChannel(int c) {
            g.markEdge(channels.get(c).u(), channels.get(c).v(), "done");
            snapshot.mark(n + c, RECORDED, "done");
        }

        /** Deliver everything still in the channels, a message from each in turn, so every marker arrives. */
        public void drain() {
            while (queue.stream().anyMatch(q -> !q.isEmpty())) {
                for (int c = 0; c < channels.size(); c++) {
                    if (!queue.get(c).isEmpty()) {
                        receive(c);
                    }
                }
            }
        }
    }

    /**
     * Play the events, then drain the channels, and return the snapshot. An event is ["send", p, q, k]
     * (p sends k tokens to q), ["receive", p, q] (the oldest message from p to q arrives) or
     * ["snapshot", p] (p starts a snapshot).
     */
    public static Snapshot chandyLamport(TracedGraph g, Tracer t, int[] tokens, List<Json> events) {
        Snapshot s = new Snapshot(g, t, tokens);
        for (Json e : events) {
            String kind = e.get(0).asString();
            int p = e.get(1).asInt();
            if (kind.equals("send")) {
                s.transfer(p, e.get(2).asInt(), e.get(3).asInt());
            } else if (kind.equals("receive")) {
                s.receive(s.channel(p, e.get(2).asInt()));
            } else if (!s.stateRecorded(p)) {
                t.note(g.label(p) + " starts a snapshot: it records its " + s.tokens(p)
                        + " tokens and sends a marker on each of its outgoing channels");
                s.recordState(p, -1);
            }
        }
        s.drain();
        int total = 0;
        for (int row = 0; row < s.table().rows(); row++) {
            total += s.table().get(row, RECORDED);
        }
        t.set("tokens in snapshot", total);
        t.note("The snapshot holds " + total + " tokens, as many as the system has always had: no token is counted"
                + " twice and none is missed");
        return s;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Recording");
        t.legend("done", "Recorded");
        TracedGraph g = t.graph("processes", input.get("graph"));
        chandyLamport(g, t, input.get("tokens").asIntArray(), input.get("events").asList());
    }
}

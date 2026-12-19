// Quorum replication: a key is kept on N replicas, a write is acknowledged once W of them have
// stored it, and a read answers once R of them have replied. Versions are numbered by the one client
// that writes, so the reader keeps the highest version it hears. When R + W > N every read quorum
// shares a replica with every write quorum, so a read sees the latest acknowledged write. After
// answering, the reader writes the newest copy back to any replica that replied with an older one (read
// repair). While a replica is down, the next node on the ring takes its copy with a hint saying whose it
// is, and hands it back when the replica returns (a sloppy quorum with hinted handoff).
package topics.systems;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class QuorumReplication {
    private QuorumReplication() {}

    private static final int VERSION = 0, VALUE = 1, HINT = 2; // the columns of the replicas table

    /** An operation: "write", "read", "down" or "up". replies are the nodes that answer, in order. */
    public record Op(String kind, int value, List<Integer> replies, int node) {}

    /** A target of a request: the node, and the replica it stands in for, or -1. */
    private record Target(int node, int owner) {}

    /** The replica a target stands in for, or -1 if it is on the preference list itself. */
    private static int ownerOf(List<Target> targets, int node) {
        for (Target target : targets) {
            if (target.node() == node) {
                return target.owner();
            }
        }
        return -1;
    }

    public static final class Cluster {
        private final TracedGraph g;
        private final Tracer t;
        private final int replicas; // nodes 0 .. replicas - 1 form the ring; the last node is the client
        private final int client;
        private final int n, r, w;
        private final int[] version; // 0: the node holds no copy of the key
        private final int[] value;
        private final int[] hint; // the replica a stand-in holds its copy for, or -1
        private final boolean[] down;
        private final String[] shown; // the mark each node shows
        private List<Integer> labelled = new ArrayList<>(); // replicas whose link to the client carries a label
        private int writes; // the client numbers its writes: version 1 is the initial value
        private int acknowledged; // the version of the latest write that reached W replicas
        private final TracedGrid table;

        public Cluster(TracedGraph g, Tracer t, int n, int r, int w, int initial) {
            this.g = g;
            this.t = t;
            this.replicas = g.size() - 1;
            this.client = replicas;
            this.n = n;
            this.r = r;
            this.w = w;
            this.version = new int[replicas];
            this.value = new int[replicas];
            this.hint = new int[replicas];
            Arrays.fill(hint, -1);
            this.down = new boolean[replicas];
            this.shown = new String[replicas];
            Arrays.fill(shown, "idle");
            List<String> rows = new ArrayList<>();
            for (int i = 0; i < replicas; i++) {
                rows.add(g.label(i));
            }
            this.table = t.table("replicas", rows, List.of("version", "value", "hint for"));
            t.set("N", n);
            t.set("R", r);
            t.set("W", w);
            for (int i = 0; i < n; i++) { // the key's preference list: the first N nodes on the ring
                store(i, 1, initial);
            }
            acknowledged = 1;
            paint();
        }

        private void store(int node, int newVersion, int newValue) {
            version[node] = newVersion;
            value[node] = newValue;
            table.set(node, VERSION, newVersion);
            table.set(node, VALUE, newValue);
        }

        /** Store a version on a node unless it has a newer one; a stand-in also records whose copy it is. */
        private void put(int node, int owner, int newVersion, int newValue) {
            if (newVersion > version[node]) {
                store(node, newVersion, newValue);
            }
            if (owner >= 0 && hint[node] != owner) {
                hint[node] = owner;
                table.setText(node, HINT, g.label(owner));
            }
        }

        /** Mark every node: down, holding a hinted copy, up to date, stale, or holding nothing. */
        private void paint() {
            int newest = Arrays.stream(version).max().orElse(0);
            for (int i = 0; i < replicas; i++) {
                String state;
                if (down[i]) {
                    state = "pivot";
                } else if (hint[i] >= 0) {
                    state = "frontier";
                } else if (version[i] == 0) {
                    state = "idle";
                } else if (version[i] == newest) {
                    state = "done";
                } else {
                    state = "rejected";
                }
                if (!state.equals(shown[i])) {
                    g.markNode(i, state);
                    shown[i] = state;
                }
            }
        }

        private void send(int node, String text) {
            g.labelEdge(client, node, text);
            if (!labelled.contains(node)) {
                labelled.add(node);
            }
        }

        private void clearLinks() {
            for (int node : labelled) {
                g.labelEdge(client, node, null);
            }
            labelled = new ArrayList<>();
        }

        /**
         * The first N nodes that are up, walking the ring from the key's home. A node beyond the
         * preference list stands in for the first replica of the list that is down.
         */
        private List<Target> targets() {
            List<Integer> missing = new ArrayList<>();
            for (int i = 0; i < n; i++) {
                if (down[i]) {
                    missing.add(i);
                }
            }
            List<Target> chosen = new ArrayList<>();
            for (int i = 0; i < replicas; i++) {
                if (chosen.size() == n) {
                    break;
                }
                if (down[i]) {
                    continue;
                }
                chosen.add(i < n ? new Target(i, -1) : new Target(i, missing.remove(0)));
            }
            return chosen;
        }

        /**
         * Send the new version to every target; the ones in replies store it and acknowledge, in that
         * order. Return whether W acknowledgements came back.
         */
        public boolean write(int newValue, List<Integer> replies) {
            clearLinks();
            writes++;
            int newVersion = writes + 1;
            t.set("operation", "write " + newValue + " as version " + newVersion);
            List<Target> targets = targets();
            for (Target target : targets) {
                send(target.node(), "put #" + newVersion);
                if (target.owner() >= 0) {
                    String owner = g.label(target.owner());
                    t.note(owner + " is down: " + g.label(target.node()) + " takes its copy, with a hint that it belongs to " + owner);
                }
            }
            int acks = 0;
            for (int node : replies) {
                int owner = ownerOf(targets, node);
                g.inspect(client, node);
                put(node, owner, newVersion, newValue);
                send(node, "ack");
                acks++;
                if (acks == w) {
                    acknowledged = newVersion;
                    t.set("acknowledged", newVersion);
                    t.note("W = " + w + " acknowledged: the client is told the write succeeded");
                }
            }
            paint();
            List<String> lost = new ArrayList<>();
            for (Target target : targets) {
                if (!replies.contains(target.node())) {
                    lost.add(g.label(target.node()));
                }
            }
            if (lost.size() == 1) {
                t.note("The put to " + lost.get(0) + " is lost: it keeps the older version");
            } else if (lost.size() > 1) {
                t.note("The puts to " + String.join(", ", lost) + " are lost: they keep the older version");
            }
            if (acks == 0) {
                t.note("No acknowledgements of W = " + w + ": the write failed");
            } else if (acks < w) {
                List<String> kept = new ArrayList<>();
                for (int node : replies) {
                    kept.add(g.label(node));
                }
                t.note("Only " + acks + " of W = " + w + " acknowledged: the client is told the write failed, yet version "
                        + newVersion + " stays on " + String.join(", ", kept) + " and nothing removes it");
            }
            return acks >= w;
        }

        /**
         * Ask every target; answer with the newest of the first R replies, then repair every replica that
         * replied with an older version. Return the value read, or -1 if fewer than R replied.
         */
        public int read(List<Integer> replies) {
            clearLinks();
            t.set("operation", "read");
            List<Target> targets = targets();
            for (Target target : targets) {
                send(target.node(), "get");
            }
            int answer = -1;
            int best = -1;
            for (int k = 0; k < replies.size(); k++) {
                int node = replies.get(k);
                g.inspect(node, client);
                int v = table.get(node, VERSION);
                int x = table.get(node, VALUE);
                send(node, v > 0 ? "#" + v + " = " + x : "no copy");
                if (k < r && v > best) {
                    best = v;
                    answer = x;
                }
                if (k == r - 1) {
                    t.set("read", answer);
                    String said = "Replies from R = " + r + ": the newest is version " + best + ", so the read returns " + answer;
                    if (best < acknowledged) {
                        t.note(said + ", a stale value, though version " + acknowledged + " was acknowledged");
                    } else {
                        t.note(said);
                    }
                }
            }
            if (replies.size() < r) {
                t.note("Only " + replies.size() + " of R = " + r + " replied: the read fails");
                return -1;
            }
            int newest = 0;
            for (int node : replies) {
                newest = Math.max(newest, version[node]);
            }
            int source = -1;
            for (int node : replies) {
                if (source < 0 && version[node] == newest) {
                    source = node;
                }
            }
            for (int node : replies) {
                if (version[node] < newest) {
                    int owner = ownerOf(targets, node);
                    put(node, owner, newest, value[source]);
                    send(node, "repair #" + newest);
                    t.note("Read repair: " + g.label(node) + " answered with an older version, so it is sent version " + newest);
                }
            }
            paint();
            return answer;
        }

        public void fail(int node) {
            clearLinks();
            down[node] = true;
            t.set("operation", g.label(node) + " goes down");
            paint();
        }

        /** The node comes back; every stand-in holding a copy for it hands the copy over and drops it. */
        public void recover(int node) {
            clearLinks();
            down[node] = false;
            t.set("operation", g.label(node) + " comes back");
            for (int holder = 0; holder < replicas; holder++) {
                if (hint[holder] != node) {
                    continue;
                }
                boolean linked = false;
                for (TracedGraph.Edge e : g.edges()) {
                    if ((e.u() == holder && e.v() == node) || (e.u() == node && e.v() == holder)) {
                        linked = true;
                    }
                }
                if (!linked) {
                    g.addEdge(holder, node);
                }
                g.labelEdge(holder, node, "handoff #" + version[holder]);
                if (version[holder] > version[node]) {
                    store(node, version[holder], value[holder]);
                }
                t.note("Hinted handoff: " + g.label(holder) + " gives " + g.label(node) + " the copy it kept for it, then deletes its own");
                hint[holder] = -1;
                version[holder] = 0;
                value[holder] = 0;
                table.clear(holder, VERSION);
                table.clear(holder, VALUE);
                table.clear(holder, HINT);
                if (linked) {
                    g.labelEdge(holder, node, null);
                } else {
                    g.removeEdge(holder, node);
                }
            }
            paint();
        }
    }

    /** Apply the operations in order and return the cluster. Replies name nodes by number. */
    public static Cluster replicate(TracedGraph g, Tracer t, int n, int r, int w, int initial, List<Op> ops) {
        Cluster cluster = new Cluster(g, t, n, r, w, initial);
        for (Op op : ops) {
            switch (op.kind()) {
                case "write" -> cluster.write(op.value(), op.replies());
                case "read" -> cluster.read(op.replies());
                case "down" -> cluster.fail(op.node());
                default -> cluster.recover(op.node());
            }
        }
        return cluster;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Up to date");
        t.legend("rejected", "Stale");
        t.legend("frontier", "Holds a hint");
        t.legend("pivot", "Down");
        TracedGraph g = t.graph("ring", input.get("graph"));
        List<String> labels = new ArrayList<>();
        for (int i = 0; i < g.size(); i++) {
            labels.add(g.label(i));
        }
        List<Op> ops = new ArrayList<>();
        for (Json item : input.get("ops").asList()) {
            String kind = item.get("op").asString();
            if (kind.equals("write") || kind.equals("read")) {
                List<Integer> replies = new ArrayList<>();
                for (Json name : item.get("replies").asList()) {
                    replies.add(labels.indexOf(name.asString()));
                }
                int value = item.has("value") ? item.get("value").asInt() : 0;
                ops.add(new Op(kind, value, replies, -1));
            } else {
                ops.add(new Op(kind, 0, List.of(), labels.indexOf(item.get("node").asString())));
            }
        }
        replicate(g, t, input.get("n").asInt(), input.get("r").asInt(), input.get("w").asInt(), input.get("initial").asInt(), ops);
    }
}

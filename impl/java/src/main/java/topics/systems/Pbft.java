// Practical Byzantine fault tolerance: 3f + 1 replicas agree on the order of client requests even when
// f of them lie. The primary of the current view assigns the request a sequence number in a pre-prepare.
// Every backup that accepts it says so to all the others in a prepare; a replica with the pre-prepare and
// 2f matching prepares is prepared, and says so in a commit. With 2f + 1 matching commits it executes the
// request. Any two sets of 2f + 1 replicas share an honest one, so two honest replicas can never execute
// different requests at the same number. If the request is not executed in time, the replicas move to the
// next view with the next primary (a view change, simplified here).
package topics.systems;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class Pbft {
    private Pbft() {}

    // The columns of the log.
    private static final int PRE_PREPARE = 0, PREPARE_A = 1, PREPARE_B = 2, COMMIT_A = 3, COMMIT_B = 4, EXECUTED = 5,
            VIEW_CHANGES = 6;
    private static final List<String> DIGESTS = List.of("a", "b"); // the two client requests waiting; a came first
    public static final String NONE = "-";

    public static final class Replicas {
        private final TracedGraph g;
        private final Tracer t;
        private final int f;
        private final int n;
        private final List<List<String>> tells; // null for an honest replica, else what faulty i sends each replica
        private final TracedGrid log;
        private final String[] prePrepared;
        private final int[][] prepares;
        private final int[][] commits;
        private final String[] prepared;
        private final String[] executed;
        private List<int[]> labelled = new ArrayList<>(); // links that carry a message label

        public Replicas(TracedGraph g, Tracer t, int f, List<List<String>> tells) {
            this.g = g;
            this.t = t;
            this.f = f;
            this.n = tells.size();
            this.tells = tells;
            List<String> rows = new ArrayList<>();
            for (int i = 0; i < n; i++) {
                rows.add(g.label(i));
            }
            this.log = t.table("log", rows,
                    List.of("pre-prepare", "prepare a", "prepare b", "commit a", "commit b", "executed", "view changes"));
            this.prePrepared = new String[n];
            Arrays.fill(prePrepared, NONE);
            this.prepares = new int[n][2];
            this.commits = new int[n][2];
            this.prepared = new String[n];
            Arrays.fill(prepared, NONE);
            this.executed = new String[n];
            Arrays.fill(executed, NONE);
            for (int i = 0; i < n; i++) {
                if (faulty(i)) {
                    g.markNode(i, "pivot");
                }
            }
        }

        public int size() {
            return n;
        }

        public boolean faulty(int i) {
            return tells.get(i) != null;
        }

        public String executedBy(int i) {
            return executed[i];
        }

        private void send(int i, int j, String text) {
            g.labelEdge(i, j, text);
            for (int[] link : labelled) {
                if ((link[0] == i && link[1] == j) || (link[0] == j && link[1] == i)) {
                    return;
                }
            }
            labelled.add(new int[] {i, j});
        }

        private void clearLinks() {
            for (int[] link : labelled) {
                g.labelEdge(link[0], link[1], null);
            }
            labelled = new ArrayList<>();
        }

        /** Replica j logs one more message for the digest; return how many it now has. */
        private int count(int[][] counts, int column, int j, String digest) {
            int d = DIGESTS.indexOf(digest);
            counts[j][d]++;
            log.set(j, column + d, counts[j][d]);
            return counts[j][d];
        }

        /**
         * Replica i sends a prepare or commit to every other replica: an honest one sends the same digest to
         * all and logs its own, a faulty one sends whatever its script says.
         */
        private void multicast(int i, String kind, String digest, int[][] counts, int column) {
            if (!faulty(i)) {
                count(counts, column, i, digest);
            }
            for (int j = 0; j < n; j++) {
                if (j == i) {
                    continue;
                }
                String said = faulty(i) ? tells.get(i).get(j) : digest;
                if (said.equals(NONE)) {
                    continue;
                }
                send(i, j, kind + " " + said);
                if (!faulty(j)) {
                    count(counts, column, j, said);
                }
            }
        }

        /** Pre-prepare, prepare and commit in one view, for sequence number 1. */
        public void runView(int view, String request) {
            int primary = view % n;
            t.set("view", view);
            t.set("primary", g.label(primary));
            if (!faulty(primary)) {
                g.markNode(primary, "active");
            }
            // Pre-prepare: the primary proposes a request for sequence number 1.
            clearLinks();
            if (!faulty(primary)) {
                prePrepared[primary] = request;
                log.setText(primary, PRE_PREPARE, request);
            }
            for (int j = 0; j < n; j++) {
                if (j == primary) {
                    continue;
                }
                String said = faulty(primary) ? tells.get(primary).get(j) : request;
                if (said.equals(NONE)) {
                    continue;
                }
                send(primary, j, "pre-prepare " + said);
                if (!faulty(j)) {
                    prePrepared[j] = said;
                    log.setText(j, PRE_PREPARE, said);
                }
            }
            // Prepare: every backup that has a pre-prepare tells all the others.
            clearLinks();
            for (int i = 0; i < n; i++) {
                if (i == primary) {
                    continue;
                }
                if (faulty(i) || !prePrepared[i].equals(NONE)) {
                    multicast(i, "prepare", prePrepared[i], prepares, PREPARE_A);
                }
            }
            for (int j = 0; j < n; j++) {
                String digest = prePrepared[j];
                if (!faulty(j) && !digest.equals(NONE) && prepares[j][DIGESTS.indexOf(digest)] >= 2 * f) {
                    prepared[j] = digest;
                    g.markNode(j, "frontier");
                }
            }
            summarise(prepared, "prepared", "the pre-prepare and 2f = " + (2 * f) + " matching prepares");
            // Commit: every prepared replica tells all the others; 2f + 1 matching commits let it execute.
            clearLinks();
            for (int i = 0; i < n; i++) {
                if (faulty(i) || !prepared[i].equals(NONE)) {
                    multicast(i, "commit", prepared[i], commits, COMMIT_A);
                }
            }
            for (int j = 0; j < n; j++) {
                String digest = prepared[j];
                if (!faulty(j) && !digest.equals(NONE) && executed[j].equals(NONE)
                        && commits[j][DIGESTS.indexOf(digest)] >= 2 * f + 1) {
                    executed[j] = digest;
                    log.setText(j, EXECUTED, digest);
                    g.markNode(j, "done");
                }
            }
            summarise(executed, "executed", "2f + 1 = " + (2 * f + 1) + " matching commits");
        }

        /** Say which honest replicas reached a step, and with which request. */
        private void summarise(String[] outcome, String verb, String needs) {
            boolean said = false;
            for (String digest : DIGESTS) {
                List<String> names = new ArrayList<>();
                for (int j = 0; j < n; j++) {
                    if (!faulty(j) && outcome[j].equals(digest)) {
                        names.add(g.label(j));
                    }
                }
                if (!names.isEmpty()) {
                    t.note(String.join(", ", names) + " " + verb + " " + digest + ": "
                            + (names.size() == 1 ? "it has " : "each has ") + needs);
                    said = true;
                }
            }
            if (!said) {
                t.note("No honest replica has " + needs + " for one request: none has " + verb + " anything");
            }
        }

        /**
         * Every replica that executed replies to the client, which accepts a result once f + 1 replies match.
         * Return the result, or "-".
         */
        public String reply() {
            int[] votes = new int[2];
            String result = NONE;
            for (int i = 0; i < n; i++) {
                if (faulty(i) || executed[i].equals(NONE)) {
                    continue;
                }
                int d = DIGESTS.indexOf(executed[i]);
                votes[d]++;
                t.set("replies", "a: " + votes[0] + ", b: " + votes[1]);
                if (votes[d] == f + 1 && result.equals(NONE)) {
                    result = executed[i];
                    t.set("client accepts", result);
                }
            }
            return result;
        }

        /**
         * The honest replicas that have not executed ask the next primary to take over. With 2f + 1 such
         * messages it starts the next view and re-proposes a request any of them had prepared, or else the
         * oldest waiting request. Return that request, or "-" if the view change stalls.
         */
        public String viewChange(int view) {
            clearLinks();
            int primary = (view + 1) % n;
            int votes = 0;
            String carried = NONE;
            for (int i = 0; i < n; i++) {
                if (faulty(i) || !executed[i].equals(NONE)) {
                    continue;
                }
                if (i != primary) {
                    send(i, primary, "view-change " + (view + 1));
                }
                if (carried.equals(NONE)) {
                    carried = prepared[i];
                }
                if (!faulty(primary)) {
                    votes++;
                    log.set(primary, VIEW_CHANGES, votes);
                }
            }
            if (faulty(primary)) {
                t.note(g.label(primary) + ", the next primary, is faulty and ignores the view change: it stalls");
                return NONE;
            }
            if (votes < 2 * f + 1) {
                t.note("Only " + votes + " view-change messages reach " + g.label(primary) + ", fewer than 2f + 1 = "
                        + (2 * f + 1) + ": the view change stalls");
                return NONE;
            }
            String request = !carried.equals(NONE) ? carried : DIGESTS.get(0);
            t.note(g.label(primary) + " has 2f + 1 = " + (2 * f + 1) + " view-change messages: it becomes primary of view "
                    + (view + 1) + " and proposes " + request + " again");
            // Everything logged in the old view is dropped; the new view starts clean.
            for (int j = 0; j < n; j++) {
                if (faulty(j)) {
                    continue;
                }
                for (int column : new int[] {PRE_PREPARE, PREPARE_A, PREPARE_B, COMMIT_A, COMMIT_B}) {
                    log.clear(j, column);
                }
                prePrepared[j] = NONE;
                prepares[j] = new int[2];
                commits[j] = new int[2];
                prepared[j] = NONE;
                if (executed[j].equals(NONE)) {
                    g.markNode(j, "idle");
                }
            }
            return request;
        }
    }

    /** Order one request. Return what each replica executed ("-" for none, and for every faulty one). */
    public static String[] order(TracedGraph g, Tracer t, int f, List<List<String>> tells) {
        Replicas replicas = new Replicas(g, t, f, tells);
        String request = DIGESTS.get(0);
        int view = 0;
        while (true) {
            replicas.runView(view, request);
            replicas.reply();
            boolean allDone = true;
            for (int i = 0; i < replicas.size(); i++) {
                if (!replicas.faulty(i) && replicas.executedBy(i).equals(NONE)) {
                    allDone = false;
                }
            }
            if (allDone) {
                break;
            }
            if (view == replicas.size() - 1) {
                t.note("Every replica has had a turn as primary: give up");
                break;
            }
            t.note("Some honest replicas have not executed anything when their timers expire: they ask for view " + (view + 1));
            request = replicas.viewChange(view);
            if (request.equals(NONE)) {
                break;
            }
            view++;
        }
        String[] executed = new String[replicas.size()];
        boolean sawA = false;
        boolean sawB = false;
        for (int i = 0; i < replicas.size(); i++) {
            executed[i] = replicas.executedBy(i);
            if (!replicas.faulty(i) && executed[i].equals(DIGESTS.get(0))) {
                sawA = true;
            }
            if (!replicas.faulty(i) && executed[i].equals(DIGESTS.get(1))) {
                sawB = true;
            }
        }
        if (sawA && sawB) {
            t.note("Honest replicas executed different requests at the same sequence number: with more than f faulty "
                    + "replicas the quorums no longer overlap in an honest one");
        }
        return executed;
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Primary");
        t.legend("frontier", "Prepared");
        t.legend("done", "Executed");
        t.legend("pivot", "Byzantine");
        TracedGraph g = t.graph("replicas", input.get("graph"));
        List<List<String>> tells = new ArrayList<>();
        List<String> labels = new ArrayList<>();
        for (int i = 0; i < g.size(); i++) {
            tells.add(null);
            labels.add(g.label(i));
        }
        for (Json liar : input.get("faulty").asList()) {
            int i = labels.indexOf(liar.get("replica").asString());
            List<String> said = new ArrayList<>();
            for (Json d : liar.get("tells").asList()) {
                said.add(d.asString());
            }
            tells.set(i, said);
        }
        order(g, t, input.get("f").asInt(), tells);
    }
}

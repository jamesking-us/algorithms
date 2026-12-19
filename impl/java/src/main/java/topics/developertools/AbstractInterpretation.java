// Abstract interpretation with intervals: run a program on ranges of values instead of values, joining
// ranges where paths meet and widening at loop headers so that the run ends, then narrow once, and use
// the ranges to prove that an array index stays in bounds.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

public final class AbstractInterpretation {
    private AbstractInterpretation() {}

    /** A bound this large stands for infinity. */
    static final int INF = 1_000_000_000;

    /** A bound as text. */
    private static String bound(int value) {
        if (value >= INF) {
            return "∞";
        }
        if (value <= -INF) {
            return "-∞";
        }
        return Integer.toString(value);
    }

    private static String interval(int lo, int hi) {
        return "[" + bound(lo) + ", " + bound(hi) + "]";
    }

    private static int clamp(long value) {
        return (int) Math.max(-INF, Math.min(INF, value));
    }

    /** The smallest state that covers both. A state holds lo and hi for each variable in turn. */
    static int[] join(int[] a, int[] b) {
        int[] out = new int[a.length];
        for (int k = 0; k < a.length; k += 2) {
            out[k] = Math.min(a[k], b[k]);
            out[k + 1] = Math.max(a[k + 1], b[k + 1]);
        }
        return out;
    }

    /** A bound that has moved since last time is not followed step by step: it jumps to infinity. */
    static int[] widen(int[] old, int[] now) {
        int[] out = new int[old.length];
        for (int k = 0; k < old.length; k += 2) {
            out[k] = now[k] >= old[k] ? old[k] : -INF;
            out[k + 1] = now[k + 1] <= old[k + 1] ? old[k + 1] : INF;
        }
        return out;
    }

    /** Take back what widening gave away: an infinite bound is replaced by the recomputed one. */
    static int[] narrow(int[] old, int[] now) {
        int[] out = new int[old.length];
        for (int k = 0; k < old.length; k += 2) {
            out[k] = old[k] == -INF ? now[k] : old[k];
            out[k + 1] = old[k + 1] == INF ? now[k + 1] : old[k + 1];
        }
        return out;
    }

    /**
     * An assignment `target = tokens`, where the tokens are one operand or `operand + operand` or
     * `operand - operand`, or an access a[target] to the array.
     */
    private record Statement(boolean access, String target, List<String> tokens) {}

    /** A condition `variable comparison constant` on an edge. */
    private record Guard(String variable, String comparison, int constant) {}

    /**
     * A control-flow graph whose block 0 is the entry, the statements of each block and a guard on each
     * edge. into[b] is the state on entry to block b, or null while no path is known to reach it.
     */
    public static final class IntervalAnalysis {
        private final TracedGraph graph;
        private final Tracer t;
        private final int n;
        private final List<List<Statement>> blocks = new ArrayList<>();
        private final List<Guard> guards = new ArrayList<>(); // null for an edge that is always taken
        private final List<int[]> edges = new ArrayList<>();
        private final List<String> variables = new ArrayList<>();
        private final int length;
        final boolean widening;
        private final int maxVisits;
        private final boolean[] widenAt; // the blocks an edge leads back to: every loop passes through one
        private final int[] entryRow;
        private final TracedGrid table;
        private final Integer[][] shown;
        final int[][] into;
        int visits = 0;

        public IntervalAnalysis(TracedGraph graph, Json input, Tracer t) {
            this.graph = graph;
            this.t = t;
            n = graph.size();
            length = input.get("length").asInt();
            widening = input.get("widening").asBoolean();
            maxVisits = input.get("max_visits").asInt();
            for (Json block : input.get("blocks").asList()) {
                List<Statement> statements = new ArrayList<>();
                for (Json item : block.asList()) {
                    boolean access = !item.has("def");
                    String name = item.get(access ? "index" : "def").asString();
                    remember(name);
                    List<String> tokens = new ArrayList<>();
                    if (!access) {
                        for (Json token : item.get("expr").asList()) {
                            tokens.add(token.asString());
                            if (token.asString().charAt(0) >= 'a' && token.asString().charAt(0) <= 'z') {
                                remember(token.asString());
                            }
                        }
                    }
                    statements.add(new Statement(access, name, tokens));
                }
                blocks.add(statements);
            }
            for (Json item : input.get("guards").asList()) {
                if (item.size() == 0) {
                    guards.add(null);
                } else {
                    guards.add(new Guard(item.get(0).asString(), item.get(1).asString(), item.get(2).asInt()));
                    remember(item.get(0).asString());
                }
            }
            widenAt = new boolean[n];
            for (TracedGraph.Edge edge : graph.edges()) {
                Guard guard = guards.get(edges.size());
                edges.add(new int[] {edge.u(), edge.v()});
                if (edge.u() >= edge.v()) {
                    widenAt[edge.v()] = true;
                }
                if (guard != null) {
                    graph.labelEdge(edge.u(), edge.v(),
                            guard.variable() + " " + guard.comparison() + " " + guard.constant());
                }
            }
            entryRow = new int[n];
            List<String> labels = new ArrayList<>();
            for (int b = 0; b < n; b++) {
                entryRow[b] = labels.size();
                labels.add(graph.label(b) + " entry");
                for (Statement statement : blocks.get(b)) {
                    labels.add(statement.access()
                            ? "a[" + statement.target() + "] = 0"
                            : statement.target() + " = " + String.join(" ", statement.tokens()));
                }
            }
            List<String> columns = new ArrayList<>();
            for (String name : variables) {
                columns.add(name + " min");
                columns.add(name + " max");
            }
            table = t.table("ranges", labels, columns);
            shown = new Integer[labels.size()][columns.size()];
            into = new int[n][];
        }

        private void remember(String name) {
            if (!variables.contains(name)) {
                variables.add(name);
            }
        }

        /** Write the range of variable v into a row of the table, if it is not there already. */
        private void show(int row, int v, int[] state) {
            for (int c = 2 * v; c <= 2 * v + 1; c++) {
                if (shown[row][c] == null || shown[row][c] != state[c]) {
                    shown[row][c] = state[c];
                    if (-INF < state[c] && state[c] < INF) {
                        table.set(row, c, state[c]);
                    } else {
                        table.setText(row, c, bound(state[c]));
                    }
                }
            }
        }

        private void showEntry(int b) {
            for (int v = 0; v < variables.size(); v++) {
                show(entryRow[b], v, into[b]);
            }
        }

        /** The range of a variable, or the single value of a constant: lo, then hi. */
        private int[] operand(String token, int[] state) {
            int v = variables.indexOf(token);
            if (v >= 0) {
                return new int[] {state[2 * v], state[2 * v + 1]};
            }
            return new int[] {Integer.parseInt(token), Integer.parseInt(token)};
        }

        /** The range of `operand`, `operand + operand` or `operand - operand`: lo, then hi. */
        private int[] evaluate(List<String> tokens, int[] state) {
            int[] first = operand(tokens.get(0), state);
            if (tokens.size() == 1) {
                return first;
            }
            int[] other = operand(tokens.get(2), state);
            if (tokens.get(1).equals("-")) {
                other = new int[] {-other[1], -other[0]};
            } else if (!tokens.get(1).equals("+")) {
                throw new IllegalArgumentException("unknown operator " + tokens.get(1));
            }
            int lo = first[0] == -INF || other[0] == -INF ? -INF : clamp((long) first[0] + other[0]);
            int hi = first[1] == INF || other[1] == INF ? INF : clamp((long) first[1] + other[1]);
            return new int[] {lo, hi};
        }

        /** The state at the end of block b, given the state at its start. */
        private int[] transfer(int b, int[] start, boolean visible) {
            int[] state = start.clone();
            for (int k = 0; k < blocks.get(b).size(); k++) {
                Statement statement = blocks.get(b).get(k);
                int v = variables.indexOf(statement.target());
                if (!statement.access()) {
                    int[] range = evaluate(statement.tokens(), state);
                    state[2 * v] = range[0];
                    state[2 * v + 1] = range[1];
                }
                if (visible) {
                    show(entryRow[b] + 1 + k, v, state);
                }
            }
            return state;
        }

        /** The part of a state in which a guard holds, or null if it holds nowhere in it. */
        private int[] refine(int[] state, Guard guard) {
            if (guard == null) {
                return state;
            }
            int v = variables.indexOf(guard.variable());
            int lo = state[2 * v];
            int hi = state[2 * v + 1];
            switch (guard.comparison()) {
                case "<" -> hi = Math.min(hi, guard.constant() - 1);
                case "<=" -> hi = Math.min(hi, guard.constant());
                case ">" -> lo = Math.max(lo, guard.constant() + 1);
                case ">=" -> lo = Math.max(lo, guard.constant());
                default -> throw new IllegalArgumentException("unknown comparison " + guard.comparison());
            }
            if (lo > hi) {
                return null;
            }
            int[] out = state.clone();
            out[2 * v] = lo;
            out[2 * v + 1] = hi;
            return out;
        }

        /**
         * Push states along the edges until none changes. Returns false if that took more than the allowed
         * number of block visits, in which case the states are not yet safe to use.
         */
        public boolean analyse() {
            int[] top = new int[2 * variables.size()]; // nothing is known about any variable on entry
            for (int v = 0; v < variables.size(); v++) {
                top[2 * v] = -INF;
                top[2 * v + 1] = INF;
            }
            into[0] = top;
            showEntry(0);
            TracedQueue worklist = t.queue("worklist", "cfg");
            boolean[] queued = new boolean[n];
            worklist.push(0);
            queued[0] = true;
            while (!worklist.isEmpty()) {
                if (visits == maxVisits) {
                    return false;
                }
                int b = worklist.pop();
                queued[b] = false;
                visits++;
                t.set("block visits", visits);
                graph.markNode(b, "active");
                int[] out = transfer(b, into[b], true);
                for (int k = 0; k < edges.size(); k++) {
                    if (edges.get(k)[0] != b) {
                        continue;
                    }
                    int s = edges.get(k)[1];
                    int[] arriving = refine(out, guards.get(k));
                    if (arriving == null) {
                        continue; // the guard cannot hold: nothing flows along this edge
                    }
                    int[] merged = into[s] == null ? arriving : join(into[s], arriving);
                    if (widening && widenAt[s] && into[s] != null) {
                        int[] widened = widen(into[s], merged);
                        if (!Arrays.equals(widened, merged)) {
                            t.note(describe(into[s], merged) + " at the loop header " + graph.label(s)
                                    + ": widening sends the moving bound to infinity instead of following it");
                        }
                        merged = widened;
                    }
                    if (!Arrays.equals(merged, into[s])) {
                        into[s] = merged;
                        showEntry(s);
                        if (!queued[s]) {
                            queued[s] = true;
                            worklist.push(s);
                        }
                    }
                }
                graph.markNode(b, "visited");
            }
            return true;
        }

        /** The first variable whose range differs between two states, in words. */
        private String describe(int[] old, int[] now) {
            for (int v = 0; v < variables.size(); v++) {
                if (old[2 * v] != now[2 * v] || old[2 * v + 1] != now[2 * v + 1]) {
                    return variables.get(v) + " grew from " + interval(old[2 * v], old[2 * v + 1]) + " to "
                            + interval(now[2 * v], now[2 * v + 1]);
                }
            }
            return "nothing changed";
        }

        /**
         * Recompute the entry state of every block once from its predecessors, in block order, and let
         * the result replace infinite bounds. Returns how many blocks improved.
         */
        public int narrowingPass() {
            int improved = 0;
            for (int b = 1; b < n; b++) {
                if (into[b] == null) {
                    continue;
                }
                int[] recomputed = null;
                for (int k = 0; k < edges.size(); k++) {
                    int p = edges.get(k)[0];
                    if (edges.get(k)[1] == b && into[p] != null) {
                        int[] arriving = refine(transfer(p, into[p], false), guards.get(k));
                        if (arriving != null) {
                            recomputed = recomputed == null ? arriving : join(recomputed, arriving);
                        }
                    }
                }
                if (recomputed == null) {
                    continue;
                }
                int[] narrowed = narrow(into[b], recomputed);
                if (!Arrays.equals(narrowed, into[b])) {
                    improved++;
                    graph.markNode(b, "active");
                    into[b] = narrowed;
                    showEntry(b);
                    graph.markNode(b, "visited");
                }
            }
            for (int b = 0; b < n; b++) {
                if (into[b] != null) {
                    transfer(b, into[b], true);
                }
            }
            return improved;
        }

        /**
         * Decide every array access: "safe" if the whole range of the index is inside the array, "alarm"
         * if some of it is outside, "unreached" if no path gets to the access.
         */
        public List<String> check() {
            List<String> verdicts = new ArrayList<>();
            for (int b = 0; b < n; b++) {
                int[] state = into[b] == null ? null : into[b].clone();
                for (int k = 0; k < blocks.get(b).size(); k++) {
                    Statement statement = blocks.get(b).get(k);
                    int row = entryRow[b] + 1 + k;
                    if (state == null) {
                        if (statement.access()) {
                            verdicts.add("unreached");
                        }
                        continue;
                    }
                    int v = variables.indexOf(statement.target());
                    if (!statement.access()) {
                        int[] range = evaluate(statement.tokens(), state);
                        state[2 * v] = range[0];
                        state[2 * v + 1] = range[1];
                        continue;
                    }
                    boolean safe = state[2 * v] >= 0 && state[2 * v + 1] <= length - 1;
                    verdicts.add(safe ? "safe" : "alarm");
                    table.mark(row, 2 * v, safe ? "done" : "target");
                    table.mark(row, 2 * v + 1, safe ? "done" : "target");
                    if (!safe) {
                        t.note("a[" + statement.target() + "] in " + graph.label(b) + ": " + statement.target()
                                + " may be anywhere in " + interval(state[2 * v], state[2 * v + 1])
                                + ", and the array has elements 0 to " + (length - 1));
                    }
                }
            }
            return verdicts;
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Index proved in bounds");
        t.legend("target", "Index may be out of bounds");
        t.set("array length", input.get("length").asInt());
        TracedGraph graph = t.graph("cfg", input.get("cfg"));
        IntervalAnalysis analysis = new IntervalAnalysis(graph, input, t);
        if (!analysis.analyse()) {
            t.note("Gave up after " + analysis.visits + " block visits with the ranges still growing: nothing is "
                    + "proved. Without widening the analysis needs as many rounds as the loop itself");
            return;
        }
        if (!analysis.widening) {
            List<String> verdicts = analysis.check();
            t.note("The ranges stopped changing after " + analysis.visits + " block visits, with no widening and "
                    + "so nothing to narrow. Accesses proved in bounds: " + Collections.frequency(verdicts, "safe")
                    + " of " + verdicts.size());
            return;
        }
        List<String> first = analysis.check();
        if (first.contains("alarm")) {
            t.note("Widening may have thrown away more than it had to: one narrowing pass, then the check again");
        } else {
            t.note("Every access is proved already. One narrowing pass tightens the infinite bounds all the same");
        }
        analysis.narrowingPass();
        List<String> verdicts = analysis.check();
        t.note("After " + analysis.visits + " block visits and one narrowing pass: "
                + Collections.frequency(verdicts, "safe") + " of " + verdicts.size()
                + " accesses proved in bounds, " + Collections.frequency(verdicts, "alarm") + " reported");
    }
}

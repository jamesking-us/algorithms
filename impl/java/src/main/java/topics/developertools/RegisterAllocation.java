// Register allocation: work out where each temporary of a piece of straight-line code is live, then
// fit the temporaries into k registers twice, by linear scan over live intervals and by colouring the
// interference graph.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.TracedStack;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class RegisterAllocation {
    private RegisterAllocation() {}

    /** The mark that stands for each register. */
    private static final String[] REGISTER_STATES = {"path", "tree", "pivot"};

    /**
     * Temporaries start with a small letter. `return` is a keyword, and a name that ends with a bracket,
     * such as `f(`, is a function.
     */
    private static boolean isVariable(String token) {
        return token.charAt(0) >= 'a' && token.charAt(0) <= 'z' && !token.endsWith("(") && !token.equals("return");
    }

    /** Tokens as source text: spaces between them, except inside the brackets of a call. */
    private static String join(List<String> tokens) {
        StringBuilder text = new StringBuilder();
        for (int k = 0; k < tokens.size(); k++) {
            if (k > 0 && !tokens.get(k - 1).endsWith("(") && !tokens.get(k).equals(")") && !tokens.get(k).equals(",")) {
                text.append(' ');
            }
            text.append(tokens.get(k));
        }
        return text.toString();
    }

    private static boolean has(int set, int v) {
        return (set >> v & 1) != 0;
    }

    private static int count(int[] registers, int wanted) {
        return (int) Arrays.stream(registers).filter(r -> r == wanted).count();
    }

    /**
     * Straight-line code over temporaries, and k registers to keep them in.
     *
     * <p>Every temporary is written before it is read. A temporary ends up in a register, or in -1 if it
     * is spilled to memory.
     */
    public static final class Allocator {
        private final Tracer t;
        private final int k;
        private final List<String> names = new ArrayList<>();
        private final List<Integer> target = new ArrayList<>(); // the temporary each statement assigns, or -1
        private final List<List<Integer>> uses = new ArrayList<>(); // the temporaries each statement reads
        private final int lines;
        private final int count;
        final int[] liveOut; // bit v is set when temporary v is needed after the statement
        private final int[] start; // first and last statement that mentions each temporary
        private final int[] end;
        private final TracedGrid live;
        private final TracedGrid result;

        public Allocator(Json code, int registers, Tracer t) {
            if (registers < 1 || registers > REGISTER_STATES.length) {
                throw new IllegalArgumentException(
                        "the number of registers must be from 1 to " + REGISTER_STATES.length);
            }
            this.t = t;
            k = registers;
            List<String> labels = new ArrayList<>();
            for (Json statement : code.asList()) {
                List<Integer> reads = new ArrayList<>();
                List<String> tokens = new ArrayList<>();
                for (Json item : statement.get("expr").asList()) {
                    String token = item.asString();
                    tokens.add(token);
                    if (isVariable(token)) {
                        int v = names.indexOf(token);
                        if (v == -1) {
                            throw new IllegalArgumentException(token + " is read before it is written");
                        }
                        if (!reads.contains(v)) {
                            reads.add(v);
                        }
                    }
                }
                uses.add(reads);
                String name = statement.has("def") ? statement.get("def").asString() : "";
                if (!name.isEmpty() && !names.contains(name)) {
                    names.add(name);
                }
                target.add(name.isEmpty() ? -1 : names.indexOf(name));
                labels.add((labels.size() + 1) + ": " + (name.isEmpty() ? "" : name + " = ") + join(tokens));
            }
            lines = labels.size();
            count = names.size();
            liveOut = new int[lines];
            start = new int[count];
            end = new int[count];
            Arrays.fill(start, -1);
            Arrays.fill(end, -1);
            live = t.table("live", labels, names);
            result = t.table("registers", List.of("linear scan", "colouring"), names);
        }

        /**
         * Walk the code backwards. A temporary is live after a statement if a later statement reads it
         * before any statement writes it again.
         */
        public void liveness() {
            int alive = 0;
            for (int line = lines - 1; line >= 0; line--) {
                liveOut[line] = alive;
                for (int v = 0; v < count; v++) {
                    if (has(alive, v)) {
                        live.mark(line, v, "done");
                    }
                }
                int assigned = target.get(line);
                if (assigned != -1) {
                    alive &= ~(1 << assigned);
                    live.setText(line, assigned, "def");
                }
                for (int v : uses.get(line)) {
                    alive |= 1 << v;
                    live.setText(line, v, v == assigned ? "both" : "use");
                }
            }
        }

        /**
         * Each temporary's interval: from the first statement that mentions it to the last. Linear scan
         * keeps no more than this, so it cannot see a gap in which the value is not needed. Returns the
         * number of cells that lie in such a gap.
         */
        public int intervals() {
            for (int line = 0; line < lines; line++) {
                List<Integer> mentioned = new ArrayList<>(uses.get(line));
                mentioned.add(target.get(line));
                for (int v : mentioned) {
                    if (v != -1) {
                        if (start[v] == -1) {
                            start[v] = line;
                        }
                        end[v] = line;
                    }
                }
            }
            int holes = 0;
            for (int v = 0; v < count; v++) {
                for (int line = start[v]; line < end[v]; line++) {
                    if (!has(liveOut[line], v)) {
                        live.mark(line, v, "visited");
                        holes++;
                    }
                }
            }
            return holes;
        }

        /** Write where a temporary lives into the table of results. */
        private void show(int row, int v, int register) {
            if (register == -1) {
                result.setText(row, v, "mem");
                result.mark(row, v, "target");
            } else {
                result.setText(row, v, "r" + (register + 1));
                result.mark(row, v, REGISTER_STATES[register]);
            }
        }

        /**
         * Take the intervals in order of their start. `active` holds the intervals that occupy a register
         * now, in order of their end. An interval that starts when every register is taken forces a
         * spill: of itself or of the active interval that ends last, whichever ends later.
         */
        public int[] linearScan() {
            List<Integer> order = new ArrayList<>();
            for (int v = 0; v < count; v++) {
                order.add(v);
            }
            order.sort((a, b) -> Integer.compare(start[a], start[b])); // a stable sort: ties stay in order
            int[] register = new int[count];
            Arrays.fill(register, -1);
            boolean[] free = new boolean[k];
            Arrays.fill(free, true);
            List<Integer> active = new ArrayList<>();
            for (int v : order) {
                while (!active.isEmpty() && end[active.get(0)] <= start[v]) {
                    free[register[active.remove(0)]] = true; // its last use is here or earlier: the register is free
                }
                if (active.size() == k) {
                    int last = active.get(active.size() - 1);
                    if (end[last] > end[v]) {
                        t.note("No register is free for " + names.get(v) + ": " + names.get(last)
                                + " is needed for longer, so it is spilled and " + names.get(v) + " takes its register");
                        register[v] = register[last];
                        register[last] = -1;
                        show(0, last, -1);
                        active.remove(active.size() - 1);
                    } else {
                        t.note("No register is free for " + names.get(v)
                                + ", and no active interval ends later than it does: " + names.get(v) + " is spilled");
                    }
                } else {
                    int spare = 0;
                    while (!free[spare]) {
                        spare++;
                    }
                    register[v] = spare;
                }
                if (register[v] != -1) {
                    free[register[v]] = false;
                    int place = 0;
                    while (place < active.size() && end[active.get(place)] <= end[v]) {
                        place++;
                    }
                    active.add(place, v);
                }
                show(0, v, register[v]);
                List<String> held = new ArrayList<>();
                for (int u : active) {
                    held.add(names.get(u));
                }
                t.set("active", String.join(" ", held));
            }
            t.set("active", null);
            return register;
        }

        /**
         * The interference graph: two temporaries are joined when one is assigned while the other is live,
         * so they cannot share a register.
         */
        public Json interference() {
            List<String> edges = new ArrayList<>();
            for (int line = 0; line < lines; line++) {
                int d = target.get(line);
                for (int v = 0; v < count; v++) {
                    if (d != -1 && v != d && has(liveOut[line], v)) {
                        String edge = "[" + Math.min(d, v) + ", " + Math.max(d, v) + "]";
                        if (!edges.contains(edge)) {
                            edges.add(edge);
                        }
                    }
                }
            }
            List<String> nodes = new ArrayList<>();
            for (String name : names) {
                nodes.add("{\"label\": \"" + name + "\"}");
            }
            return Json.parse("{\"directed\": false, \"nodes\": [" + String.join(", ", nodes) + "], \"edges\": ["
                    + String.join(", ", edges) + "]}");
        }

        /**
         * Simplify: keep removing a temporary with fewer than k neighbours left, since whatever its
         * neighbours get, a register will remain for it. If none is left, remove the one with the most
         * neighbours and hope. Select: put them back in reverse order, each in the lowest register that
         * none of its neighbours has; one that finds none is spilled.
         */
        public int[] colour(TracedGraph graph) {
            List<List<Integer>> neighbours = new ArrayList<>();
            for (int v = 0; v < count; v++) {
                neighbours.add(new ArrayList<>());
            }
            for (TracedGraph.Edge edge : graph.edges()) {
                neighbours.get(edge.u()).add(edge.v());
                neighbours.get(edge.v()).add(edge.u());
            }
            int[] degree = new int[count];
            for (int v = 0; v < count; v++) {
                degree[v] = neighbours.get(v).size();
                graph.setValue(v, degree[v]);
            }
            boolean[] removed = new boolean[count];
            TracedStack stack = t.stack("stack", "interference");
            for (int round = 0; round < count; round++) {
                int pick = -1;
                for (int v = 0; v < count; v++) {
                    if (!removed[v] && degree[v] < k) {
                        pick = v;
                        break;
                    }
                }
                if (pick == -1) {
                    for (int v = 0; v < count; v++) {
                        if (!removed[v] && (pick == -1 || degree[v] > degree[pick])) {
                            pick = v;
                        }
                    }
                    graph.markNode(pick, "frontier");
                    t.note("Every temporary left has as many neighbours as there are registers, or more: "
                            + names.get(pick) + " has the most, so it is removed in the hope that a register is left for it");
                }
                removed[pick] = true;
                stack.push(pick);
                graph.markNode(pick, "rejected");
                for (int u : neighbours.get(pick)) {
                    if (!removed[u]) {
                        degree[u]--;
                        graph.setValue(u, degree[u]);
                    }
                }
            }
            int[] register = new int[count];
            Arrays.fill(register, -1);
            while (!stack.isEmpty()) {
                int v = stack.pop();
                boolean[] taken = new boolean[k];
                for (int u : graph.neighbors(v)) {
                    if (!removed[u] && register[u] != -1) {
                        taken[register[u]] = true;
                    }
                }
                removed[v] = false;
                int spare = 0;
                while (spare < k && taken[spare]) {
                    spare++;
                }
                if (spare < k) {
                    register[v] = spare;
                    graph.markNode(v, REGISTER_STATES[spare]);
                } else {
                    graph.markNode(v, "target");
                    t.note("No register is left for " + names.get(v) + ": its neighbours hold every one, so it is spilled");
                }
                show(1, v, register[v]);
            }
            return register;
        }
    }

    public static void run(Json input, Tracer t) {
        int k = input.get("registers").asInt();
        t.legend("done", "Live after this line");
        t.legend("visited", "In the interval, not live");
        t.legend("rejected", "Removed from the graph");
        t.legend("frontier", "May have to be spilled");
        t.legend("target", "Spilled to memory");
        for (int r = 0; r < Math.min(k, REGISTER_STATES.length); r++) {
            t.legend(REGISTER_STATES[r], "In register r" + (r + 1));
        }
        t.set("registers", k);
        Allocator allocator = new Allocator(input.get("code"), k, t);
        allocator.liveness();
        int holes = allocator.intervals();
        if (holes > 0) {
            t.note("Some intervals have gaps in which the value is not needed. Linear scan keeps the register "
                    + "through the gap; the interference graph does not join temporaries across it");
        }
        int[] scan = allocator.linearScan();
        TracedGraph graph = t.graph("interference", allocator.interference());
        int[] coloured = allocator.colour(graph);
        t.set("spilled by linear scan", count(scan, -1));
        t.set("spilled by colouring", count(coloured, -1));
    }
}

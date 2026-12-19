// SSA construction: find which block dominates which, place a phi function wherever two definitions of
// a variable can meet, and rename so that every name is assigned exactly once.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class SsaConstruction {
    private SsaConstruction() {}

    /**
     * Variables start with a small letter. `if` and `return` are keywords, and a name that ends with a
     * bracket, such as `f(`, is a function.
     */
    private static boolean isVariable(String token) {
        return token.charAt(0) >= 'a' && token.charAt(0) <= 'z' && !token.endsWith("(")
                && !token.equals("if") && !token.equals("return");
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

    /** An assignment (target is not empty), a branch or a return. */
    private record Statement(String target, List<String> tokens) {}

    /** A phi function at the top of a block: one argument for each predecessor of the block. */
    static final class Phi {
        final int variable;
        String target = "";
        final String[] arguments;
        int row = -1; // its row in the table of code

        Phi(int variable, int arguments) {
            this.variable = variable;
            this.arguments = new String[arguments];
            Arrays.fill(this.arguments, "");
        }
    }

    /**
     * A control-flow graph whose block 0 is the entry, and the statements of each block.
     *
     * <p>A set of blocks is one integer with bit b set when block b is in it.
     */
    public static final class SsaBuilder {
        private final TracedGraph graph;
        private final Tracer t;
        private final int n;
        private final List<List<Integer>> successors = new ArrayList<>();
        private final List<List<Integer>> predecessors = new ArrayList<>();
        private final List<List<Statement>> blocks = new ArrayList<>();
        private final List<String> variables = new ArrayList<>(); // in order of first appearance
        private final int[] firstRow; // the row of each block's first statement in the table of code
        private final TracedGrid code;
        final int[] dom;
        final int[] idom;
        final int[] frontier;
        final List<List<Phi>> phis = new ArrayList<>();
        final List<List<String>> renamed = new ArrayList<>(); // the statements of each block in SSA form
        private final int[] counter;
        private final List<List<Integer>> stack = new ArrayList<>();

        public SsaBuilder(TracedGraph graph, Json input, Tracer t) {
            this.graph = graph;
            this.t = t;
            n = graph.size();
            for (int b = 0; b < n; b++) {
                successors.add(new ArrayList<>());
                predecessors.add(new ArrayList<>());
                blocks.add(new ArrayList<>());
                phis.add(new ArrayList<>());
                renamed.add(new ArrayList<>());
            }
            for (TracedGraph.Edge edge : graph.edges()) {
                successors.get(edge.u()).add(edge.v());
                predecessors.get(edge.v()).add(edge.u());
            }
            if (!predecessors.get(0).isEmpty()) {
                throw new IllegalArgumentException("the entry block must have no predecessor");
            }
            boolean[] seen = new boolean[n];
            seen[0] = true;
            int reached = 1;
            ArrayDeque<Integer> pending = new ArrayDeque<>(List.of(0));
            while (!pending.isEmpty()) {
                int u = pending.pop();
                for (int v : successors.get(u)) {
                    if (!seen[v]) {
                        seen[v] = true;
                        reached++;
                        pending.push(v);
                    }
                }
            }
            if (reached < n) {
                throw new IllegalArgumentException("every block must be reachable from the entry");
            }
            firstRow = new int[n];
            List<String> labels = new ArrayList<>();
            int widest = 1; // the most names one statement reads, or one phi merges
            for (int b = 0; b < n; b++) {
                firstRow[b] = labels.size();
                widest = Math.max(widest, predecessors.get(b).size());
                for (Json item : input.get(b).asList()) {
                    String target = item.has("def") ? item.get("def").asString() : "";
                    List<String> tokens = new ArrayList<>();
                    List<String> names = new ArrayList<>(List.of(target));
                    for (Json token : item.get("expr").asList()) {
                        tokens.add(token.asString());
                        if (isVariable(token.asString())) {
                            names.add(token.asString());
                        }
                    }
                    widest = Math.max(widest, names.size() - 1);
                    for (String name : names) {
                        if (!name.isEmpty() && !variables.contains(name)) {
                            variables.add(name);
                        }
                    }
                    String text = target.isEmpty() ? join(tokens) : target + " = " + join(tokens);
                    labels.add(graph.label(b) + ": " + text);
                    blocks.get(b).add(new Statement(target, tokens));
                }
            }
            List<String> columns = new ArrayList<>(List.of("defines"));
            for (int k = 0; k < widest; k++) {
                columns.add("arg " + (k + 1));
            }
            code = t.table("code", labels, columns);
            dom = new int[n];
            idom = new int[n];
            Arrays.fill(idom, -1);
            frontier = new int[n];
            counter = new int[variables.size()];
            for (int v = 0; v < variables.size(); v++) {
                stack.add(new ArrayList<>(List.of(0))); // version 0 is the value a variable has on entry
            }
        }

        private static boolean has(int set, int b) {
            return (set >> b & 1) != 0;
        }

        /** The labels of a set of blocks. */
        private String names(int set) {
            List<String> labels = new ArrayList<>();
            for (int b = 0; b < n; b++) {
                if (has(set, b)) {
                    labels.add(graph.label(b));
                }
            }
            return String.join(" ", labels);
        }

        /**
         * dom[b], the blocks that are on every path from the entry to b. Returns the number of passes.
         *
         * <p>The entry is dominated only by itself. Every other block starts with all blocks and is cut down
         * to itself plus what all its predecessors agree on, until a whole pass changes nothing.
         */
        public int dominators() {
            int everything = (1 << n) - 1;
            for (int b = 0; b < n; b++) {
                dom[b] = b == 0 ? 1 : everything;
                t.set("dom " + graph.label(b), names(dom[b]));
            }
            int passes = 0;
            boolean changed = true;
            while (changed) {
                changed = false;
                passes++;
                t.set("pass", passes);
                for (int b = 1; b < n; b++) {
                    graph.markNode(b, "active");
                    int agreed = everything;
                    for (int p : predecessors.get(b)) {
                        graph.inspect(p, b);
                        agreed &= dom[p];
                    }
                    agreed |= 1 << b;
                    if (agreed != dom[b]) {
                        dom[b] = agreed;
                        t.set("dom " + graph.label(b), names(agreed));
                        changed = true;
                    }
                    graph.markNode(b, "idle");
                }
            }
            t.set("pass", null);
            return passes;
        }

        /**
         * idom[b], the closest block that dominates b and is not b. These links form a tree with the entry
         * at its root.
         *
         * <p>The dominators of a block lie on one chain from the entry, so the closest is the one with the
         * most dominators of its own.
         */
        public void immediateDominators() {
            for (int b = 1; b < n; b++) {
                int best = -1;
                for (int d = 0; d < n; d++) {
                    if (d != b && has(dom[b], d)) {
                        if (best == -1 || Integer.bitCount(dom[d]) > Integer.bitCount(dom[best])) {
                            best = d;
                        }
                    }
                }
                idom[b] = best;
            }
            for (int b = 0; b < n; b++) {
                t.set("dom " + graph.label(b), null);
            }
            for (int b = 1; b < n; b++) {
                t.set("idom " + graph.label(b), graph.label(idom[b]));
            }
        }

        /**
         * frontier[b]: the blocks where b's dominance ends. Such a block has a predecessor that b
         * dominates, but b does not strictly dominate the block itself.
         *
         * <p>For each block with several predecessors, climb the idom links from each predecessor and
         * stop at the block's own immediate dominator: every block passed has it in its frontier.
         */
        public void frontiers() {
            for (int b = 0; b < n; b++) {
                if (predecessors.get(b).size() < 2) {
                    continue;
                }
                for (int p : predecessors.get(b)) {
                    graph.inspect(p, b);
                    int runner = p;
                    while (runner != idom[b]) {
                        if (!has(frontier[runner], b)) {
                            frontier[runner] |= 1 << b;
                            t.set("DF " + graph.label(runner), names(frontier[runner]));
                        }
                        runner = idom[runner];
                    }
                }
            }
        }

        /**
         * Give a variable a phi at every block in the dominance frontier of a block that assigns it. The
         * phi is itself an assignment, so its block's frontier counts too. Returns the number placed.
         */
        public int placePhis() {
            int placed = 0;
            for (int v = 0; v < variables.size(); v++) {
                String name = variables.get(v);
                ArrayDeque<Integer> work = new ArrayDeque<>();
                for (int b = 0; b < n; b++) {
                    if (blocks.get(b).stream().anyMatch(s -> s.target().equals(name))) {
                        work.add(b);
                    }
                }
                if (work.isEmpty()) {
                    continue;
                }
                t.set("variable", name);
                boolean[] queued = new boolean[n];
                for (int b : work) {
                    queued[b] = true;
                    graph.markNode(b, "done");
                }
                boolean[] hasPhi = new boolean[n];
                int found = 0;
                while (!work.isEmpty()) {
                    int b = work.remove();
                    for (int d = 0; d < n; d++) {
                        if (has(frontier[b], d) && !hasPhi[d]) {
                            hasPhi[d] = true;
                            Phi phi = new Phi(v, predecessors.get(d).size());
                            phis.get(d).add(phi);
                            found++;
                            graph.markNode(d, "target");
                            phi.row = code.addRow(graph.label(d) + ": " + name + " = phi");
                            code.mark(phi.row, 0, "target");
                            t.note("Phi for " + name + " at " + graph.label(d) + ": it is in the dominance frontier of "
                                    + graph.label(b) + ", which assigns " + name);
                            if (!queued[d]) {
                                queued[d] = true;
                                work.add(d);
                            }
                        }
                    }
                }
                if (found == 0) {
                    t.note("No phi for " + name + ": the blocks that assign it have empty dominance frontiers");
                }
                for (int b = 0; b < n; b++) {
                    if (queued[b]) {
                        graph.markNode(b, "idle");
                    }
                }
                placed += found;
            }
            t.set("variable", null);
            return placed;
        }

        /** The name that variable v goes by at this point of the walk. */
        private String current(int v) {
            return variables.get(v) + stack.get(v).get(stack.get(v).size() - 1);
        }

        /** A new name for variable v, which is from now on the current one. */
        private String fresh(int v) {
            counter[v]++;
            stack.get(v).add(counter[v]);
            return current(v);
        }

        /**
         * Rename block b, tell the phis of its successors which name arrives from b, rename the blocks b
         * immediately dominates, and then forget the names b introduced. Called on the entry, this walks
         * the whole dominator tree.
         */
        public void rename(int b) {
            graph.markNode(b, "active");
            List<Integer> pushed = new ArrayList<>();
            for (Phi phi : phis.get(b)) {
                phi.target = fresh(phi.variable);
                pushed.add(phi.variable);
                code.setText(phi.row, 0, phi.target);
            }
            for (int k = 0; k < blocks.get(b).size(); k++) {
                Statement statement = blocks.get(b).get(k);
                int row = firstRow[b] + k;
                List<String> tokens = new ArrayList<>();
                int reads = 0;
                for (String token : statement.tokens()) {
                    if (isVariable(token)) {
                        String name = current(variables.indexOf(token));
                        tokens.add(name);
                        reads++;
                        code.setText(row, reads, name);
                    } else {
                        tokens.add(token);
                    }
                }
                String text = join(tokens);
                if (!statement.target().isEmpty()) {
                    int v = variables.indexOf(statement.target());
                    String name = fresh(v);
                    pushed.add(v);
                    code.setText(row, 0, name);
                    text = name + " = " + text;
                }
                renamed.get(b).add(text);
                t.set("in SSA form", text);
            }
            for (int s : successors.get(b)) {
                int position = predecessors.get(s).indexOf(b);
                if (!phis.get(s).isEmpty()) {
                    graph.inspect(b, s);
                }
                for (Phi phi : phis.get(s)) {
                    phi.arguments[position] = current(phi.variable);
                    code.setText(phi.row, 1 + position, phi.arguments[position]);
                }
            }
            for (int child = 1; child < n; child++) {
                if (idom[child] == b) {
                    rename(child);
                }
            }
            for (int k = pushed.size() - 1; k >= 0; k--) {
                List<Integer> versions = stack.get(pushed.get(k));
                versions.remove(versions.size() - 1);
            }
            graph.markNode(b, "visited");
        }

        /** Run every step. Returns the number of phi functions placed. */
        public int build() {
            dominators();
            immediateDominators();
            frontiers();
            int placed = placePhis();
            rename(0);
            t.set("in SSA form", null);
            return placed;
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Assigns the variable");
        t.legend("target", "Gets a phi");
        t.legend("visited", "Renamed");
        t.legend("active", "Being renamed");
        TracedGraph graph = t.graph("cfg", input.get("cfg"));
        SsaBuilder builder = new SsaBuilder(graph, input.get("blocks"), t);
        int placed = builder.build();
        if (placed == 0) {
            t.note("No two definitions of a variable ever meet, so no phi was needed: every name is assigned once");
        } else {
            t.note(placed + " phi function" + (placed == 1 ? "" : "s")
                    + " placed: every name is now assigned exactly once");
        }
    }
}

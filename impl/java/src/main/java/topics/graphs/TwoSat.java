// 2-SAT: decide whether clauses of two literals can all hold at once, from the strongly connected components of the implication graph.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedStack;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class TwoSat {
    private TwoSat() {}

    /** Literal +i (variable i is true) is node 2(i - 1); literal -i (it is false) is the node after it. */
    private static int node(int literal) {
        return 2 * (Math.abs(literal) - 1) + (literal < 0 ? 1 : 0);
    }

    /** The edges of the implication graph: a clause (a or b) means "not a implies b" and "not b implies a". */
    public static List<int[]> implications(Json clauses) {
        List<int[]> edges = new ArrayList<>();
        for (Json clause : clauses.asList()) {
            int a = clause.get(0).asInt();
            int b = clause.get(1).asInt();
            edges.add(new int[] {node(-a), node(b)});
            if (a != b) {
                edges.add(new int[] {node(-b), node(a)});
            }
        }
        return edges;
    }

    /**
     * Return a value for each variable that makes every clause true, or null if there is none.
     * Node 2i of g is variable i, node 2i + 1 its negation, and every edge is an implication.
     */
    public static List<Boolean> satisfy(TracedGraph g, Tracer t) {
        int[] component = stronglyConnectedComponents(g, t);
        List<Boolean> values = new ArrayList<>();
        for (int i = 0; i < g.size() / 2; i++) {
            int x = 2 * i;
            int notX = 2 * i + 1;
            if (component[x] == component[notX]) {
                g.markNode(x, "rejected");
                g.markNode(notX, "rejected");
                t.note(g.label(x) + " and " + g.label(notX) + " are in one component, so each implies the other: no values work");
                return null;
            }
            // Components are numbered in topological order. Make true the literal whose component comes later:
            // nothing it leads to can lead back to its negation.
            boolean value = component[x] > component[notX];
            g.markNode(value ? x : notX, "path");
            g.markNode(value ? notX : x, "rejected");
            t.set(g.label(x), value ? "true" : "false");
            values.add(value);
        }
        return values;
    }

    /** Kosaraju's algorithm. Returns each node's component, numbered from 1 in topological order. */
    private static int[] stronglyConnectedComponents(TracedGraph g, Tracer t) {
        List<List<Integer>> incoming = new ArrayList<>(); // the graph with every edge reversed
        for (int u = 0; u < g.size(); u++) {
            incoming.add(new ArrayList<>());
        }
        for (TracedGraph.Edge edge : g.edges()) {
            incoming.get(edge.v()).add(edge.u());
        }
        TracedStack finished = t.stack("finished", "g");

        t.set("pass", 1);
        boolean[] visited = new boolean[g.size()];
        for (int start = 0; start < g.size(); start++) {
            if (!visited[start]) {
                explore(g, t, start, visited, finished);
            }
        }

        t.set("pass", 2);
        int[] component = new int[g.size()]; // 0 means not assigned yet
        int count = 0;
        while (!finished.isEmpty()) {
            int root = finished.pop();
            if (component[root] == 0) {
                count++;
                t.set("components", count);
                collect(g, t, root, count, incoming, component);
            }
        }
        return component;
    }

    /** First pass: depth-first search that stacks each node at the moment it finishes. */
    private static void explore(TracedGraph g, Tracer t, int u, boolean[] visited, TracedStack finished) {
        t.enter("explore", "node", g.label(u));
        visited[u] = true;
        g.markNode(u, "active");
        for (int v : g.neighbors(u)) {
            if (!visited[v]) {
                explore(g, t, v, visited, finished);
            }
        }
        g.markNode(u, "visited");
        finished.push(u);
        t.exit();
    }

    /** Second pass: walk edges backwards from u, gathering every unassigned node that can reach it. */
    private static void collect(
            TracedGraph g, Tracer t, int u, int number, List<List<Integer>> incoming, int[] component) {
        t.enter("collect", "node", g.label(u));
        component[u] = number;
        g.setValue(u, number);
        g.markNode(u, "done");
        for (int p : incoming.get(u)) {
            g.inspect(p, u);
            if (component[p] == 0) {
                g.markEdge(p, u, "tree");
                collect(g, t, p, number, incoming, component);
            }
        }
        t.exit();
    }

    /** The clauses written out, such as "(x1 ∨ ¬x2) ∧ (x2 ∨ x3)". */
    private static String formula(Json literals, Json clauses) {
        List<String> parts = new ArrayList<>();
        for (Json clause : clauses.asList()) {
            String a = literals.get(node(clause.get(0).asInt())).get("label").asString();
            String b = literals.get(node(clause.get(1).asInt())).get("label").asString();
            parts.add("(" + a + " ∨ " + b + ")");
        }
        return String.join(" ∧ ", parts);
    }

    /**
     * A directed graph in the standard input shape, which is what the tracer builds graphs from.
     * It is written out as JSON text and parsed; labels must not contain quotes or backslashes.
     */
    private static Json graphSpec(Json literals, List<int[]> edges) {
        StringBuilder text = new StringBuilder("{\"directed\": true, \"nodes\": [");
        List<Json> nodes = literals.asList();
        for (int k = 0; k < nodes.size(); k++) {
            Json node = nodes.get(k);
            text.append(k == 0 ? "" : ", ").append("{\"label\": \"").append(node.get("label").asString()).append('"');
            if (node.has("x") && node.has("y")) {
                text.append(", \"x\": ").append(node.get("x").asDouble());
                text.append(", \"y\": ").append(node.get("y").asDouble());
            }
            text.append('}');
        }
        text.append("], \"edges\": [");
        for (int k = 0; k < edges.size(); k++) {
            text.append(k == 0 ? "" : ", ").append('[').append(edges.get(k)[0]).append(", ").append(edges.get(k)[1]).append(']');
        }
        return Json.parse(text.append("]}").toString());
    }

    public static void run(Json input, Tracer t) {
        Json literals = input.get("literals");
        Json clauses = input.get("clauses");
        t.set("formula", formula(literals, clauses));
        satisfy(t.graph("g", graphSpec(literals, implications(clauses))), t);
    }
}

// Graph representations: one edge list stored as an adjacency matrix and as adjacency lists.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedBuckets;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class GraphRepresentations {
    private GraphRepresentations() {}

    /** One row and one column per node: matrix[u][v] is 1 when there is an edge from u to v. */
    public static TracedGrid buildMatrix(TracedGraph g, Tracer t) {
        int n = g.size();
        List<String> labels = new ArrayList<>();
        for (int u = 0; u < n; u++) {
            labels.add(g.label(u));
        }
        TracedGrid matrix = t.table("matrix", labels, labels);
        for (int u = 0; u < n; u++) {
            for (int v = 0; v < n; v++) {
                matrix.set(u, v, 0); // every pair of nodes gets a cell, edge or no edge
            }
        }
        return matrix;
    }

    /** One list per node, empty to begin with: lists[u] will hold the neighbours of u. */
    public static TracedBuckets buildLists(TracedGraph g, Tracer t) {
        return t.buckets("lists", g.size());
    }

    /** Record the edge from u to v in both structures. An undirected edge is recorded both ways. */
    public static void addEdge(TracedGrid matrix, TracedBuckets lists, int u, int v, boolean directed) {
        matrix.set(u, v, 1);
        lists.put(u, v);
        if (!directed) {
            matrix.set(v, u, 1);
            lists.put(v, u);
        }
    }

    /** Is there an edge from u to v? One cell answers it. */
    public static boolean matrixHasEdge(TracedGrid matrix, int u, int v) {
        return matrix.get(u, v) == 1;
    }

    /** Where v is in the list of u, or -1 if there is no edge from u to v. Scans the list. */
    public static int listPosition(TracedBuckets lists, int u, int v) {
        lists.probe(u);
        for (int i = 0; i < lists.size(u); i++) {
            if (lists.key(u, i) == v) {
                return i;
            }
        }
        return -1;
    }

    /** The neighbours of u: every column of row u has to be read. */
    public static List<Integer> matrixNeighbours(TracedGrid matrix, int u) {
        List<Integer> neighbours = new ArrayList<>();
        for (int v = 0; v < matrix.cols(); v++) {
            if (matrix.get(u, v) == 1) {
                neighbours.add(v);
            }
        }
        return neighbours;
    }

    /** The neighbours of u: its list is the answer. */
    public static List<Integer> listNeighbours(TracedBuckets lists, int u) {
        lists.probe(u);
        List<Integer> neighbours = new ArrayList<>();
        for (int i = 0; i < lists.size(u); i++) {
            neighbours.add(lists.key(u, i));
        }
        return neighbours;
    }

    /** The labels of some nodes as one piece of text, for display. */
    private static String names(TracedGraph g, List<Integer> nodes) {
        List<String> labels = new ArrayList<>();
        for (int v : nodes) {
            labels.add(g.label(v));
        }
        return labels.isEmpty() ? "none" : String.join(" ", labels);
    }

    /** Answer "is there an edge from u to v?" with each structure and show what each one read. */
    public static boolean askEdge(TracedGraph g, TracedGrid matrix, TracedBuckets lists, Tracer t, int u, int v) {
        t.set("question", "edge " + g.label(u) + " to " + g.label(v) + "?");
        g.markNode(u, "active");
        g.markNode(v, "target");
        boolean found = matrixHasEdge(matrix, u, v);
        t.set("matrix cells read", 1);
        int position = listPosition(lists, u, v);
        t.set("list entries read", position != -1 ? position + 1 : lists.size(u));
        t.set("answer", found ? "yes" : "no");
        g.markNode(u, "idle");
        g.markNode(v, "idle");
        return found;
    }

    /** Answer "who are the neighbours of u?" with each structure and show what each one read. */
    public static List<Integer> askNeighbours(TracedGraph g, TracedGrid matrix, TracedBuckets lists, Tracer t, int u) {
        t.set("question", "neighbours of " + g.label(u) + "?");
        g.markNode(u, "active");
        List<Integer> fromMatrix = matrixNeighbours(matrix, u);
        t.set("matrix cells read", matrix.cols());
        List<Integer> fromLists = listNeighbours(lists, u);
        t.set("list entries read", fromLists.size());
        for (int v : fromLists) {
            g.markNode(v, "frontier");
        }
        t.set("answer", names(g, fromLists));
        for (int v : fromLists) {
            g.markNode(v, "idle");
        }
        g.markNode(u, "idle");
        return fromMatrix;
    }

    public static void run(Json input, Tracer t) {
        TracedGraph g = t.graph("g", input.get("graph"));
        TracedGrid matrix = buildMatrix(g, t);
        TracedBuckets lists = buildLists(g, t);
        for (TracedGraph.Edge edge : g.edges()) {
            g.markEdge(edge.u(), edge.v(), "done");
            addEdge(matrix, lists, edge.u(), edge.v(), g.directed());
        }
        for (Json query : input.get("edge_queries").asList()) {
            askEdge(g, matrix, lists, t, query.get(0).asInt(), query.get(1).asInt());
        }
        for (Json query : input.get("neighbour_queries").asList()) {
            askNeighbours(g, matrix, lists, t, query.asInt());
        }
    }
}

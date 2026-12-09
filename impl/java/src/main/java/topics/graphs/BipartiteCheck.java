// Bipartite check: try to split the nodes into two sides so that every edge crosses between them.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

public final class BipartiteCheck {
    private BipartiteCheck() {}

    /**
     * If the graph is bipartite, side[u] is 0 or 1 and cycle is empty. Otherwise cycle lists the
     * nodes of a cycle of odd length, which proves that no split exists.
     */
    public record Result(int[] side, List<Integer> cycle) {}

    /** Two-colour an undirected graph breadth-first, one connected component at a time. */
    public static Result check(TracedGraph g, Tracer t) {
        int[] side = new int[g.size()];
        Arrays.fill(side, -1);
        int[] parent = new int[g.size()];
        Arrays.fill(parent, -1);
        TracedQueue queue = t.queue("queue", "g");

        for (int start = 0; start < g.size(); start++) {
            if (side[start] != -1) {
                continue; // already coloured as part of an earlier component
            }
            side[start] = 0;
            g.setValue(start, 0);
            g.markNode(start, "frontier");
            queue.push(start);
            while (!queue.isEmpty()) {
                int u = queue.pop();
                g.markNode(u, "active");
                for (int v : g.neighbors(u)) {
                    if (side[v] == -1) {
                        side[v] = 1 - side[u]; // a neighbour must go on the other side
                        parent[v] = u;
                        g.setValue(v, side[v]);
                        g.markEdge(u, v, "tree");
                        g.markNode(v, "frontier");
                        queue.push(v);
                    } else if (side[v] == side[u]) {
                        List<Integer> cycle = oddCycle(g, parent, u, v);
                        t.note(g.label(u) + " and " + g.label(v) + " are joined but on the same side: not bipartite");
                        return new Result(side, cycle);
                    }
                }
                g.markNode(u, "visited");
            }
        }

        t.note("Every edge joins side 0 to side 1: the graph is bipartite");
        return new Result(side, List.of());
    }

    /** Two nodes on the same side are at the same depth: climb from both until the climbs meet. */
    private static List<Integer> oddCycle(TracedGraph g, int[] parent, int u, int v) {
        List<Integer> upFromU = new ArrayList<>(List.of(u));
        List<Integer> upFromV = new ArrayList<>(List.of(v));
        g.markEdge(u, v, "path");
        while (u != v) {
            g.markEdge(u, parent[u], "path");
            g.markEdge(v, parent[v], "path");
            u = parent[u];
            v = parent[v];
            upFromU.add(u);
            upFromV.add(v);
        }
        upFromV.remove(upFromV.size() - 1); // the meeting point is already at the end of the other climb
        Collections.reverse(upFromV);
        upFromU.addAll(upFromV);
        return upFromU;
    }

    public static void run(Json input, Tracer t) {
        check(t.graph("g", input.get("graph")), t);
    }
}

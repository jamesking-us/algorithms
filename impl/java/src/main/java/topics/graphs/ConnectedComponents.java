// Connected components: split an undirected graph into its separate pieces.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedQueue;
import algoviz.Tracer;

public final class ConnectedComponents {
    private ConnectedComponents() {}

    /** Return the component number of each node. Components are numbered from 1 as they are found. */
    public static int[] label(TracedGraph g, Tracer t) {
        int[] component = new int[g.size()]; // 0 means not reached yet
        int count = 0;
        TracedQueue queue = t.queue("queue", "g");

        for (int start = 0; start < g.size(); start++) {
            if (component[start] != 0) {
                continue; // already part of an earlier component
            }
            count++;
            t.set("components", count);
            component[start] = count;
            g.setValue(start, count);
            g.markNode(start, "frontier");
            queue.push(start);

            while (!queue.isEmpty()) {
                int u = queue.pop();
                g.markNode(u, "active");
                for (int v : g.neighbors(u)) {
                    if (component[v] == 0) {
                        component[v] = count;
                        g.setValue(v, count);
                        g.markEdge(u, v, "tree");
                        g.markNode(v, "frontier");
                        queue.push(v);
                    }
                }
                g.markNode(u, "visited");
            }
        }
        return component;
    }

    public static void run(Json input, Tracer t) {
        label(t.graph("g", input.get("graph")), t);
    }
}

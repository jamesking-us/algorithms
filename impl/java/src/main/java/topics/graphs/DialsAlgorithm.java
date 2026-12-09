// Dial's algorithm: Dijkstra for small whole-number weights, with a ring of buckets in place of the priority queue.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedBuckets;
import algoviz.TracedGraph;
import algoviz.Tracer;
import java.util.Arrays;

public final class DialsAlgorithm {
    private DialsAlgorithm() {}

    private static final int UNREACHED = Integer.MAX_VALUE;

    /** The position of node in a bucket. */
    static int find(TracedBuckets buckets, int bucket, int node) {
        int i = 0;
        while (buckets.peekKey(bucket, i) != node) {
            i++;
        }
        return i;
    }

    /**
     * Return the cost of the cheapest route from source to each node (Integer.MAX_VALUE if none).
     *
     * <p>Every weight must be a whole number from 0 to the largest weight C. A node waits in the bucket for its
     * distance modulo C + 1: the distances waiting at any moment span at most C + 1 values, so each bucket only ever
     * holds nodes at one distance.
     */
    public static int[] dial(TracedGraph g, Tracer t, int source) {
        int largest = 0;
        for (TracedGraph.Edge e : g.edges()) {
            largest = Math.max(largest, (int) e.weight());
        }
        TracedBuckets buckets = t.buckets("buckets", largest + 1);
        t.note("The largest weight is " + largest + ", so " + (largest + 1)
                + " buckets: a node at distance d waits in bucket d mod " + (largest + 1));
        int[] dist = new int[g.size()];
        Arrays.fill(dist, UNREACHED);
        int[] parent = new int[g.size()];
        Arrays.fill(parent, -1);

        dist[source] = 0;
        g.setValue(source, 0);
        g.markNode(source, "frontier");
        buckets.put(0, source, 0, g.label(source));
        int waiting = 1;
        int d = 0; // the distance whose bucket is being emptied
        while (waiting > 0) {
            int b = d % (largest + 1);
            t.set("distance", d);
            buckets.probe(b);
            while (buckets.size(b) > 0) {
                int u = buckets.peekKey(b, 0);
                buckets.remove(b, 0);
                waiting -= 1;
                g.markNode(u, "active");
                for (int v : g.neighbors(u)) {
                    int candidate = d + (int) g.weight(u, v);
                    if (candidate < dist[v]) {
                        if (dist[v] != UNREACHED) { // v is waiting already: it moves to an earlier bucket
                            g.markEdge(parent[v], v, "idle");
                            int old = dist[v] % (largest + 1);
                            buckets.remove(old, find(buckets, old, v));
                            waiting -= 1;
                        }
                        dist[v] = candidate;
                        parent[v] = u;
                        g.setValue(v, candidate);
                        g.markEdge(u, v, "tree");
                        g.markNode(v, "frontier");
                        buckets.put(candidate % (largest + 1), v, candidate, g.label(v));
                        waiting += 1;
                    }
                }
                g.markNode(u, "done");
            }
            d += 1;
        }
        return dist;
    }

    public static void run(Json input, Tracer t) {
        dial(t.graph("g", input.get("graph")), t, input.get("source").asInt());
    }
}

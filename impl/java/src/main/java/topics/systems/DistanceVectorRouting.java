// Distance-vector routing: every router keeps its best known distance to every destination and the
// neighbour that route goes through. In each round, routers whose distances changed send their whole
// vector to their neighbours, and each router that hears something recomputes every distance as the
// cheapest link cost plus that neighbour's distance (Bellman-Ford, run by the routers themselves).
// Good news spreads quickly; after a link fails, routers can count to infinity, which is capped.
package topics.systems;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

public final class DistanceVectorRouting {
    private DistanceVectorRouting() {}

    /** A link change: at the start of round `round`, link u-v gets the new cost. */
    public record Change(int round, int u, int v, int cost) {}

    /**
     * The vector router u sends to neighbour v. With poisoned reverse, u tells v that destinations it
     * reaches through v are unreachable, so v never routes back through u.
     */
    private static int[] advertisement(int[][] dist, int[][] via, int u, int v, int infinity, boolean poisonedReverse) {
        int[] vector = dist[u].clone();
        if (poisonedReverse) {
            for (int d = 0; d < vector.length; d++) {
                if (d != u && via[u][d] == v) {
                    vector[d] = infinity;
                }
            }
        }
        return vector;
    }

    /**
     * Show whether edge u-v carries a route to the watched destination: one way, both ways (a loop),
     * or not at all.
     */
    private static void markRoute(TracedGraph g, int[][] via, int watch, int u, int v) {
        boolean there = via[u][watch] == v;
        boolean back = via[v][watch] == u;
        g.markEdge(u, v, there && back ? "path" : there || back ? "tree" : "idle");
    }

    /**
     * Run rounds until no router's vector changes and no link change is left, or maxRounds. A cost of
     * infinity takes a link down. Return every router's final distances.
     */
    public static int[][] distanceVector(TracedGraph g, Tracer t, int infinity, int watch, List<Change> changes,
            boolean poisonedReverse, int maxRounds) {
        int n = g.size();
        List<String> labels = new ArrayList<>();
        for (int u = 0; u < n; u++) {
            labels.add(g.label(u));
        }
        TracedGrid table = t.table("distances", labels, labels); // row u: router u's distance to each destination
        List<List<Integer>> neighbours = new ArrayList<>();
        for (int u = 0; u < n; u++) {
            neighbours.add(new ArrayList<>());
        }
        for (TracedGraph.Edge e : g.edges()) {
            neighbours.get(e.u()).add(e.v());
            neighbours.get(e.v()).add(e.u());
        }
        int[][] dist = new int[n][n];
        int[][] via = new int[n][n]; // the neighbour each route goes through
        for (int u = 0; u < n; u++) {
            Arrays.fill(dist[u], infinity);
            Arrays.fill(via[u], -1);
        }
        int[][][] heard = new int[n][n][]; // heard[u][v]: v's last vector to u, or null
        for (int u = 0; u < n; u++) {
            dist[u][u] = 0;
            via[u][u] = u;
            table.set(u, u, 0);
        }
        g.markNode(watch, "target");
        g.setValue(watch, 0);

        List<Integer> advertise = new ArrayList<>(); // at first every router sends its vector
        for (int u = 0; u < n; u++) {
            advertise.add(u);
        }
        List<int[]> marked = new ArrayList<>(); // cells that changed in the last round
        int rounds = 0;
        int nextChange = 0;
        while (rounds < maxRounds) {
            if (advertise.isEmpty()) {
                if (nextChange == changes.size()) {
                    t.note("No vector changed in round " + rounds + ": the tables have converged");
                    return dist;
                }
                t.note("No vector changed in round " + rounds + ": the tables have converged, until a link changes");
                rounds = Math.max(rounds, changes.get(nextChange).round() - 1);
            }
            rounds++;
            t.set("round", rounds);
            boolean[] hears = new boolean[n]; // routers that must recompute

            while (nextChange < changes.size() && changes.get(nextChange).round() <= rounds) {
                Change change = changes.get(nextChange);
                nextChange++;
                int u = change.u();
                int v = change.v();
                g.setWeight(u, v, change.cost());
                if (change.cost() >= infinity) {
                    g.labelEdge(u, v, "down");
                    t.note("The link " + labels.get(u) + "-" + labels.get(v) + " goes down");
                } else {
                    g.labelEdge(u, v, null);
                    t.note("The link " + labels.get(u) + "-" + labels.get(v) + " now costs " + change.cost());
                }
                hears[u] = true;
                hears[v] = true;
                for (int w : new int[] {u, v}) {
                    if (!advertise.contains(w)) {
                        advertise.add(w); // tell the new neighbour, if it is one, what it can reach
                    }
                }
                Collections.sort(advertise);
            }

            for (int u : advertise) {
                for (int v : neighbours.get(u)) {
                    if (g.weight(u, v) < infinity) {
                        g.inspect(u, v);
                        heard[v][u] = advertisement(dist, via, u, v, infinity, poisonedReverse);
                        hears[v] = true;
                    }
                }
            }

            for (int[] cell : marked) {
                table.mark(cell[0], cell[1], dist[cell[0]][cell[1]] >= infinity ? "rejected" : "idle");
            }
            marked.clear();
            advertise.clear();
            for (int u = 0; u < n; u++) {
                if (!hears[u]) {
                    continue;
                }
                boolean changed = false;
                for (int d = 0; d < n; d++) {
                    if (d == u) {
                        continue;
                    }
                    int best = infinity;
                    int hop = -1;
                    for (int v : neighbours.get(u)) {
                        int cost = (int) g.weight(u, v);
                        if (cost >= infinity || heard[u][v] == null) {
                            continue; // the link is down, or v has said nothing yet
                        }
                        int candidate = Math.min(cost + heard[u][v][d], infinity);
                        if (candidate < best) {
                            best = candidate;
                            hop = v;
                        }
                    }
                    if (best == dist[u][d] && hop == via[u][d]) {
                        continue;
                    }
                    int old = via[u][d];
                    dist[u][d] = best;
                    via[u][d] = hop;
                    changed = true;
                    table.set(u, d, best);
                    table.mark(u, d, "frontier");
                    marked.add(new int[] {u, d});
                    if (d == watch) {
                        g.setValue(u, best);
                        if (old != hop && old >= 0) {
                            markRoute(g, via, watch, u, old);
                        }
                        if (old != hop && hop >= 0) {
                            markRoute(g, via, watch, u, hop);
                        }
                    }
                }
                if (changed) {
                    advertise.add(u);
                }
            }
        }
        t.note("Stopped after " + maxRounds + " rounds");
        return dist;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Changed");
        t.legend("rejected", "Unreachable");
        t.legend("tree", "Route");
        t.legend("path", "Routing loop");
        t.legend("target", "Destination");
        TracedGraph g = t.graph("network", input.get("graph"));
        List<Change> changes = new ArrayList<>();
        for (Json c : input.get("changes").asList()) {
            changes.add(new Change(c.get(0).asInt(), c.get(1).asInt(), c.get(2).asInt(), c.get(3).asInt()));
        }
        distanceVector(g, t, input.get("infinity").asInt(), input.get("watch").asInt(), changes,
                input.get("poisoned_reverse").asBoolean(), input.get("max_rounds").asInt());
    }
}

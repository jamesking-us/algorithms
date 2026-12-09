// Beam search: breadth-first search that keeps only the few most promising states at each level.
package topics.gamesearch;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedPriorityQueue;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

public final class BeamSearch {
    private BeamSearch() {}

    /**
     * Search outwards from `start` one level at a time, keeping at each level only the `width` states
     * that look closest to the goal by the estimate `guess`. Returns a path to the goal, or an empty list
     * if the beam runs dry: the states that would have led there were dropped on the way.
     */
    public static List<Integer> search(TracedGraph graph, int[] guess, int start, int goal, int width, Tracer t) {
        TracedQueue beam = t.queue("beam", "map");
        TracedPriorityQueue candidates = t.priorityQueue("candidates", "map");
        boolean[] seen = new boolean[graph.size()];
        int[] parent = new int[graph.size()];
        Arrays.fill(parent, -1);
        seen[start] = true;
        beam.push(start);
        graph.markNode(start, "active");
        int level = 0;
        if (start == goal) {
            return goalPath(graph, parent, start, goal, level, t);
        }
        while (!beam.isEmpty()) {
            level++;
            t.set("level", level);
            // Every state in the beam proposes the states one step on that have not been seen before.
            while (!beam.isEmpty()) {
                int u = beam.pop();
                graph.markNode(u, "visited");
                for (int v : graph.neighbors(u)) {
                    if (!seen[v]) {
                        seen[v] = true;
                        parent[v] = u;
                        candidates.push(v, guess[v]);
                        graph.markNode(v, "frontier");
                    }
                }
            }
            // Only the best `width` of them go on; the rest are dropped for good.
            int kept = 0;
            while (!candidates.isEmpty()) {
                int v = candidates.pop();
                if (kept < width) {
                    kept++;
                    beam.push(v);
                    graph.markNode(v, "active");
                    graph.markEdge(parent[v], v, "tree");
                    if (v == goal) {
                        return goalPath(graph, parent, start, goal, level, t);
                    }
                } else {
                    graph.markNode(v, "rejected");
                }
            }
        }
        t.note("The beam is empty after " + level + " levels: every way to the goal went through a state that was dropped");
        return List.of();
    }

    /** Follow the parents back from the goal and mark the path found. */
    private static List<Integer> goalPath(TracedGraph graph, int[] parent, int start, int goal, int level, Tracer t) {
        List<Integer> path = new ArrayList<>();
        path.add(goal);
        while (path.get(path.size() - 1) != start) {
            path.add(parent[path.get(path.size() - 1)]);
        }
        Collections.reverse(path);
        for (int k = 0; k < path.size(); k++) {
            graph.markNode(path.get(k), "path");
            if (k > 0) {
                graph.markEdge(path.get(k - 1), path.get(k), "path");
            }
        }
        t.note("The goal entered the beam at level " + level + ": a path of " + (path.size() - 1) + " steps");
        return path;
    }

    public static void run(Json input, Tracer t) {
        TracedGraph graph = t.graph("map", input.get("map"));
        int[] guess = input.get("guess").asIntArray();
        for (int node = 0; node < graph.size(); node++) {
            graph.setValue(node, guess[node]);
        }
        int goal = input.get("goal").asInt();
        graph.markNode(goal, "target");
        search(graph, guess, input.get("start").asInt(), goal, input.get("width").asInt(), t);
    }
}

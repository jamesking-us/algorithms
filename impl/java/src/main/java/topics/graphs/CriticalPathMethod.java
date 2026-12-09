// Critical path method: earliest and latest start of every task in a project, and the chain of tasks that cannot slip.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.TracedList;
import algoviz.Tracer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class CriticalPathMethod {
    private CriticalPathMethod() {}

    // The rows of the table.
    private static final int DURATION = 0, EARLY_START = 1, EARLY_FINISH = 2, LATE_START = 3, LATE_FINISH = 4,
            SLACK = 5;

    /** The length of the project and the slack of every task. */
    public record Schedule(int length, int[] slack) {}

    /** Kahn's algorithm, untraced except for the order it produces. */
    static int[] topologicalOrder(TracedGraph g, Tracer t) {
        int[] indegree = new int[g.size()];
        List<List<Integer>> successors = new ArrayList<>();
        for (int u = 0; u < g.size(); u++) {
            successors.add(new ArrayList<>());
        }
        for (TracedGraph.Edge e : g.edges()) {
            indegree[e.v()] += 1;
            successors.get(e.u()).add(e.v());
        }
        TracedList order = t.list("order", "g");
        ArrayDeque<Integer> ready = new ArrayDeque<>();
        for (int u = 0; u < g.size(); u++) {
            if (indegree[u] == 0) {
                ready.add(u);
            }
        }
        while (!ready.isEmpty()) {
            int u = ready.poll();
            order.append(u);
            for (int v : successors.get(u)) {
                indegree[v] -= 1;
                if (indegree[v] == 0) {
                    ready.add(v);
                }
            }
        }
        return order.toArray();
    }

    /**
     * Return the length of the project and the slack of every task.
     *
     * <p>Node u is a task that takes duration[u]; an edge u -> v says that v cannot start before u finishes. The
     * graph must have no cycle.
     */
    public static Schedule criticalPath(TracedGraph g, TracedGrid schedule, Tracer t, int[] duration) {
        int n = g.size();
        for (int u = 0; u < n; u++) {
            schedule.set(DURATION, u, duration[u]);
            g.setValue(u, 0);
        }
        int[] order = topologicalOrder(g, t);

        // Forward pass: a task can start once the last of the tasks before it has finished.
        int[] earlyStart = new int[n];
        int[] earlyFinish = new int[n];
        for (int u : order) {
            g.markNode(u, "active");
            schedule.set(EARLY_START, u, earlyStart[u]);
            earlyFinish[u] = earlyStart[u] + duration[u];
            schedule.set(EARLY_FINISH, u, earlyFinish[u]);
            for (int v : g.neighbors(u)) {
                if (earlyFinish[u] > earlyStart[v]) {
                    earlyStart[v] = earlyFinish[u];
                    g.setValue(v, earlyStart[v]);
                }
            }
            g.markNode(u, "visited");
        }
        int length = 0;
        for (int u = 0; u < n; u++) {
            length = Math.max(length, earlyFinish[u]);
        }
        t.set("project length", length);

        // Backward pass: a task must finish before the first of the tasks after it has to start.
        t.note("Backward pass, from the end: the latest each task may finish without delaying the project");
        for (int u = 0; u < n; u++) {
            g.clearValue(u);
        }
        int[] lateStart = new int[n];
        int[] lateFinish = new int[n];
        Arrays.fill(lateFinish, length);
        int[] slack = new int[n];
        for (int k = order.length - 1; k >= 0; k--) {
            int u = order[k];
            g.markNode(u, "active");
            for (int v : g.neighbors(u)) {
                if (lateStart[v] < lateFinish[u]) {
                    lateFinish[u] = lateStart[v];
                }
            }
            schedule.set(LATE_FINISH, u, lateFinish[u]);
            lateStart[u] = lateFinish[u] - duration[u];
            schedule.set(LATE_START, u, lateStart[u]);
            slack[u] = lateStart[u] - earlyStart[u];
            schedule.set(SLACK, u, slack[u]);
            g.setValue(u, slack[u]);
            g.markNode(u, slack[u] == 0 ? "path" : "done");
        }

        // A dependency is critical when it joins two critical tasks with no gap between them.
        for (TracedGraph.Edge e : g.edges()) {
            if (slack[e.u()] == 0 && slack[e.v()] == 0 && earlyFinish[e.u()] == earlyStart[e.v()]) {
                g.markEdge(e.u(), e.v(), "path");
            }
        }
        return new Schedule(length, slack);
    }

    public static void run(Json input, Tracer t) {
        t.legend("path", "Critical");
        t.legend("done", "Has slack");
        TracedGraph g = t.graph("g", input.get("graph"));
        List<String> labels = new ArrayList<>();
        for (int u = 0; u < g.size(); u++) {
            labels.add(g.label(u));
        }
        TracedGrid schedule = t.table("schedule",
                List.of("duration", "earliest start", "earliest finish", "latest start", "latest finish", "slack"),
                labels);
        criticalPath(g, schedule, t, input.get("durations").asIntArray());
    }
}

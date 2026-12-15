// Task graph and shared task list: tasks with durations and dependencies, and a pool of agents that
// claim work from one shared list. A task goes on the list when everything it depends on is done; an
// idle agent takes the task at the head of the list; the clock jumps to the next finish. A task whose
// attempt fails goes back on the list. The agents are stand-ins: a task simply takes its duration.
package topics.agents;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class TaskGraphScheduling {
    private TaskGraphScheduling() {}

    private static final int STATE = 0, AGENT = 1, START = 2, END = 3, TRIES = 4; // the columns of the board
    private static final List<String> COLUMNS = List.of("state", "agent", "start", "end", "tries");

    /** When the last task ends, and for every task the start of its successful attempt and its end. */
    public record Schedule(int finish, int[] start, int[] end) {}

    /** Put a task that nothing blocks any more on the shared list. */
    private static void post(TracedGraph g, TracedGrid board, TracedQueue ready, int u) {
        ready.push(u);
        g.markNode(u, "frontier");
        board.setText(u, STATE, "ready");
        board.mark(u, STATE, "frontier");
    }

    /**
     * Run every task of the graph with the given number of agents. An edge u -> v says v depends on u; the
     * graph has no cycle. failures[u] is how many attempts at task u fail before one succeeds.
     */
    public static Schedule schedule(TracedGraph g, TracedGrid board, TracedQueue ready, Tracer t, int[] durations, int agents,
            int[] failures) {
        int n = g.size();
        int[] waiting = new int[n]; // dependencies of each task that are not done yet
        for (TracedGraph.Edge edge : g.edges()) {
            waiting[edge.v()]++;
        }
        int[] left = failures.clone(); // failures still to come
        int[] tries = new int[n];
        int[] start = new int[n];
        int[] end = new int[n];
        int[] holds = new int[agents]; // the task each agent is working on, -1 if it is idle
        Arrays.fill(holds, -1);
        int[] until = new int[agents]; // when that task's attempt ends
        int time = 0;
        t.set("time", time);
        for (int u = 0; u < n; u++) {
            if (waiting[u] == 0) {
                post(g, board, ready, u);
            } else {
                board.setText(u, STATE, "wait");
            }
        }
        int done = 0;
        while (done < n) {
            // Every idle agent claims the task at the head of the shared list.
            for (int a = 0; a < agents; a++) {
                if (holds[a] < 0 && !ready.isEmpty()) {
                    int u = ready.pop();
                    holds[a] = u;
                    until[a] = time + durations[u];
                    tries[u]++;
                    start[u] = time;
                    g.markNode(u, "active");
                    board.setText(u, STATE, "run");
                    board.mark(u, STATE, "active");
                    board.set(u, AGENT, a + 1);
                    board.set(u, START, time);
                    board.set(u, TRIES, tries[u]);
                }
            }
            // Nothing changes until an attempt ends: the clock jumps to the earliest end.
            time = -1;
            for (int a = 0; a < agents; a++) {
                if (holds[a] >= 0 && (time < 0 || until[a] < time)) {
                    time = until[a];
                }
            }
            t.set("time", time);
            for (int a = 0; a < agents; a++) {
                if (holds[a] < 0 || until[a] != time) {
                    continue;
                }
                int u = holds[a];
                holds[a] = -1;
                if (left[u] > 0) { // the attempt failed: back on the list for whoever is free
                    left[u]--;
                    g.markNode(u, "rejected");
                    board.setText(u, STATE, "fail");
                    board.mark(u, STATE, "rejected");
                    t.note("The attempt at " + g.label(u) + " fails at time " + time + ": the task goes back on the list");
                    ready.push(u);
                    continue;
                }
                done++;
                end[u] = time;
                g.markNode(u, "done");
                board.set(u, END, time);
                board.setText(u, STATE, "done");
                board.mark(u, STATE, "done");
                for (int v : g.neighbors(u)) {
                    waiting[v]--;
                    if (waiting[v] == 0) {
                        post(g, board, ready, v); // its last dependency is done: no longer blocked
                    }
                }
            }
        }
        return new Schedule(time, start, end);
    }

    private static List<String> labels(TracedGraph g) {
        List<String> out = new ArrayList<>();
        for (int u = 0; u < g.size(); u++) {
            out.add(g.label(u));
        }
        return out;
    }

    /** The finish time with a pool of the given size, worked out without drawing anything. */
    private static int finishTime(Json input, int agents) {
        Tracer quiet = Tracer.none();
        TracedGraph g = quiet.graph("tasks", input.get("graph"));
        TracedGrid board = quiet.table("board", labels(g), COLUMNS);
        return schedule(g, board, quiet.queue("task list"), quiet, input.get("durations").asIntArray(), agents,
                input.get("failures").asIntArray()).finish();
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Ready");
        t.legend("active", "Running");
        t.legend("done", "Done");
        t.legend("rejected", "Failed");
        t.legend("path", "This run");
        TracedGraph g = t.graph("tasks", input.get("graph"));
        int n = g.size();
        TracedGrid board = t.table("board", labels(g), COLUMNS);
        TracedQueue ready = t.queue("task list", "tasks");
        int agents = input.get("agents").asInt();
        schedule(g, board, ready, t, input.get("durations").asIntArray(), agents, input.get("failures").asIntArray());
        // The same plan with pools of other sizes.
        TracedGrid pool = t.table("pool", List.of("1 agent", "2 agents", "3 agents", "no limit"), List.of("finish time"));
        for (int k = 1; k <= 3; k++) {
            pool.set(k - 1, 0, finishTime(input, k));
            if (k == agents) {
                pool.mark(k - 1, 0, "path");
            }
        }
        int shortest = finishTime(input, n); // an agent for every task: only the dependencies hold anything back
        pool.set(3, 0, shortest);
        t.note("With an agent for every task the plan still takes " + shortest
                + ": the chains of dependent tasks, not the size of the pool, set that floor");
    }
}

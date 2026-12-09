// A* search on a grid: Dijkstra's algorithm steered by an estimate of the distance to go.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPriorityQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

public final class AStar {
    private AStar() {}

    /** The number of steps from a to b if there were no walls: never an overestimate. */
    private static int manhattan(TracedGrid grid, int a, int b) {
        return Math.abs(grid.row(a) - grid.row(b)) + Math.abs(grid.col(a) - grid.col(b));
    }

    /** Return the cells of a shortest path from start to goal, or an empty list if there is none. */
    public static List<Integer> findPath(TracedGrid grid, Tracer t, int start, int goal) {
        int unreached = grid.size();
        int[] cost = new int[grid.size()];
        Arrays.fill(cost, unreached);
        int[] parent = new int[grid.size()];
        Arrays.fill(parent, -1);
        boolean[] done = new boolean[grid.size()];
        TracedPriorityQueue openSet = t.priorityQueue("open", "grid");

        grid.markCell(goal, "target");
        cost[start] = 0;
        grid.setCell(start, 0);
        grid.markCell(start, "frontier");
        openSet.push(start, manhattan(grid, start, goal));

        while (!openSet.isEmpty()) {
            int u = openSet.pop();
            if (done[u]) {
                continue; // a stale entry: u was expanded earlier at a lower cost
            }
            done[u] = true;
            grid.markCell(u, "active");
            if (u == goal) {
                break;
            }
            for (int v : grid.neighbors(u)) {
                int candidate = cost[u] + 1;
                if (candidate < cost[v]) {
                    cost[v] = candidate;
                    parent[v] = u;
                    grid.setCell(v, candidate);
                    grid.markCell(v, "frontier");
                    openSet.push(v, candidate + manhattan(grid, v, goal));
                }
            }
            grid.markCell(u, "visited");
        }

        List<Integer> path = new ArrayList<>();
        if (done[goal]) {
            int cell = goal;
            while (cell != -1) {
                path.add(cell);
                grid.markCell(cell, "path");
                cell = parent[cell];
            }
            Collections.reverse(path);
        } else {
            t.note("The open set is empty: there is no route to the goal");
        }
        return path;
    }

    public static void run(Json input, Tracer t) {
        TracedGrid grid = t.grid("grid", input.get("grid"));
        Json start = input.get("start");
        Json goal = input.get("goal");
        findPath(grid, t, grid.cell(start.get(0).asInt(), start.get(1).asInt()),
                grid.cell(goal.get(0).asInt(), goal.get(1).asInt()));
    }
}

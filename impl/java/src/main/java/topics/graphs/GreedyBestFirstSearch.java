// Greedy best-first search on a grid: always expand the cell that looks closest to the goal.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPriorityQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

public final class GreedyBestFirstSearch {
    private GreedyBestFirstSearch() {}

    /** The number of steps from a to b if there were no walls. */
    private static int manhattan(TracedGrid grid, int a, int b) {
        return Math.abs(grid.row(a) - grid.row(b)) + Math.abs(grid.col(a) - grid.col(b));
    }

    /** Return the cells of a path from start to goal, not always a shortest one, or an empty list if there is none. */
    public static List<Integer> findPath(TracedGrid grid, Tracer t, int start, int goal) {
        int[] parent = new int[grid.size()];
        Arrays.fill(parent, -1);
        boolean[] discovered = new boolean[grid.size()];
        TracedPriorityQueue openSet = t.priorityQueue("open", "grid");

        grid.markCell(goal, "target");
        discovered[start] = true;
        grid.setCell(start, manhattan(grid, start, goal));
        grid.markCell(start, "frontier");
        openSet.push(start, manhattan(grid, start, goal));

        boolean reached = false;
        while (!openSet.isEmpty()) {
            int u = openSet.pop();
            grid.markCell(u, "active");
            if (u == goal) {
                reached = true;
                break;
            }
            for (int v : grid.neighbors(u)) {
                if (!discovered[v]) {
                    discovered[v] = true;
                    parent[v] = u; // the first way in is kept, however long it was
                    int estimate = manhattan(grid, v, goal);
                    grid.setCell(v, estimate);
                    grid.markCell(v, "frontier");
                    openSet.push(v, estimate);
                }
            }
            grid.markCell(u, "visited");
        }

        List<Integer> path = new ArrayList<>();
        if (reached) {
            int cell = goal;
            while (cell != -1) {
                path.add(cell);
                grid.markCell(cell, "path");
                cell = parent[cell];
            }
            Collections.reverse(path);
            t.set("steps", path.size() - 1);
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

// Theta*: A* on a grid whose paths may run at any angle, because a cell may take its parent's parent as its own when it can see it.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPriorityQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

public final class ThetaStar {
    private ThetaStar() {}

    // The four straight steps, then the diagonals.
    private static final int[][] STEPS = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}, {-1, 1}, {1, 1}, {1, -1}, {-1, -1}};

    /**
     * The square root by Newton's iteration.
     *
     * <p>Lengths along a line at any angle need real square roots. Newton's iteration is written out, with a fixed
     * number of steps, so that all four languages of this site compute exactly the same numbers. In your own code,
     * call the library's sqrt.
     */
    static double squareRoot(double value) {
        if (value <= 0.0) {
            return 0.0;
        }
        double root = (value + 1.0) / 2.0; // never below the true root
        for (int i = 0; i < 40; i++) {
            root = (root + value / root) / 2.0;
        }
        return root;
    }

    /** The straight-line distance between the centres of two cells. */
    static double distance(TracedGrid grid, int a, int b) {
        int dr = grid.row(a) - grid.row(b);
        int dc = grid.col(a) - grid.col(b);
        return squareRoot(dr * dr + dc * dc);
    }

    static boolean isOpen(TracedGrid grid, int r, int c) {
        return r >= 0 && r < grid.rows() && c >= 0 && c < grid.cols() && !grid.isWall(r, c);
    }

    /** A step to one of the eight neighbours. A diagonal step may not cut a corner: both cells beside it must be open. */
    static boolean canStep(TracedGrid grid, int r, int c, int dr, int dc) {
        return isOpen(grid, r + dr, c + dc) && isOpen(grid, r + dr, c) && isOpen(grid, r, c + dc);
    }

    /**
     * The cells that the straight segment from the centre of a to the centre of b passes through, after a.
     *
     * <p>Only whole numbers are used. {@code error} says which grid line the segment crosses next: a line between
     * columns if it is positive, a line between rows if it is negative, and a corner of four cells if it is zero.
     * At a corner the segment also touches the two cells beside it; with {@code corners} they are included.
     */
    static List<Integer> lineCells(TracedGrid grid, int a, int b, boolean corners) {
        int r = grid.row(a), c = grid.col(a);
        int rEnd = grid.row(b), cEnd = grid.col(b);
        int rows = Math.abs(rEnd - r), cols = Math.abs(cEnd - c);
        int stepR = rEnd > r ? 1 : -1;
        int stepC = cEnd > c ? 1 : -1;
        int error = cols - rows;
        List<Integer> cells = new ArrayList<>();
        while (r != rEnd || c != cEnd) {
            if (error > 0) {
                c += stepC;
                error -= 2 * rows;
            } else if (error < 0) {
                r += stepR;
                error += 2 * cols;
            } else {
                if (corners) {
                    cells.add(grid.cell(r, c + stepC));
                    cells.add(grid.cell(r + stepR, c));
                }
                r += stepR;
                c += stepC;
                error += 2 * cols - 2 * rows;
            }
            cells.add(grid.cell(r, c));
        }
        return cells;
    }

    /** Whether the segment between the centres of a and b touches no wall. */
    static boolean lineOfSight(TracedGrid grid, int a, int b) {
        for (int cell : lineCells(grid, a, b, true)) {
            if (grid.isWall(grid.row(cell), grid.col(cell))) {
                return false;
            }
        }
        return true;
    }

    /** Return the turning points of a short any-angle path from start to goal, or an empty list if there is none. */
    public static List<Integer> thetaStar(TracedGrid grid, Tracer t, int start, int goal) {
        double[] cost = new double[grid.size()];
        int[] parent = new int[grid.size()];
        Arrays.fill(parent, -1);
        boolean[] done = new boolean[grid.size()];
        TracedPriorityQueue openSet = t.priorityQueue("open", "grid");
        boolean explained = false;
        int expanded = 0;

        grid.markCell(goal, "target");
        parent[start] = start;
        grid.setReal(grid.row(start), grid.col(start), 0.0);
        grid.markCell(start, "frontier");
        openSet.push(start, distance(grid, start, goal));

        while (!openSet.isEmpty()) {
            int u = openSet.pop();
            if (done[u]) {
                continue; // a stale entry: u was expanded earlier at a lower cost
            }
            done[u] = true;
            expanded++;
            t.set("expanded", expanded);
            grid.markCell(u, "active");
            if (u == goal) {
                break;
            }
            int r = grid.row(u), c = grid.col(u);
            for (int[] step : STEPS) {
                int dr = step[0], dc = step[1];
                if (!canStep(grid, r, c, dr, dc)) {
                    continue;
                }
                int v = grid.cell(r + dr, c + dc);
                if (done[v]) {
                    continue;
                }
                int p = parent[u];
                int via;
                double candidate;
                if (lineOfSight(grid, p, v)) {
                    via = p; // straight from u's parent, skipping u
                    candidate = cost[p] + distance(grid, p, v);
                } else {
                    via = u; // one step from u, as in A*
                    candidate = cost[u] + distance(grid, u, v);
                }
                if (parent[v] == -1 || candidate < cost[v]) {
                    cost[v] = candidate;
                    parent[v] = via;
                    grid.setReal(r + dr, c + dc, candidate);
                    grid.markCell(v, "frontier");
                    openSet.push(v, candidate + distance(grid, v, goal));
                    if (via != u && !explained) {
                        explained = true;
                        t.note("(" + (r + dr) + ", " + (c + dc) + ") can see (" + grid.row(via) + ", " + grid.col(via)
                                + "), the parent of (" + r + ", " + c + "): its cost is measured along the straight line from there");
                    }
                }
            }
            grid.markCell(u, "visited");
        }

        if (!done[goal]) {
            t.note("The open set is empty: there is no route to the goal");
            return new ArrayList<>();
        }
        List<Integer> points = new ArrayList<>();
        points.add(goal);
        while (points.get(points.size() - 1) != start) {
            points.add(parent[points.get(points.size() - 1)]);
        }
        Collections.reverse(points);
        for (int k = 1; k < points.size(); k++) {
            for (int cell : lineCells(grid, points.get(k - 1), points.get(k), false)) {
                grid.markCell(cell, "path");
            }
        }
        for (int point : points) {
            grid.markCell(point, "pivot");
        }
        t.set("Theta* length", cost[goal]);
        return points;
    }

    /** What plain A* found: its path, its length and how many cells it expanded. */
    record AStarResult(List<Integer> path, double length, int expanded) {}

    /** Plain A* with the same eight steps and the same estimate. */
    static AStarResult aStar(TracedGrid grid, Tracer t, int start, int goal) {
        double[] cost = new double[grid.size()];
        int[] parent = new int[grid.size()];
        Arrays.fill(parent, -1);
        boolean[] done = new boolean[grid.size()];
        TracedPriorityQueue queue = t.priorityQueue("a-star queue");
        parent[start] = start;
        queue.push(start, distance(grid, start, goal));
        int expanded = 0;
        while (!queue.isEmpty()) {
            int u = queue.pop();
            if (done[u]) {
                continue;
            }
            done[u] = true;
            expanded++;
            if (u == goal) {
                break;
            }
            int r = grid.row(u), c = grid.col(u);
            for (int[] step : STEPS) {
                if (canStep(grid, r, c, step[0], step[1])) {
                    int v = grid.cell(r + step[0], c + step[1]);
                    double candidate = cost[u] + distance(grid, u, v);
                    if (parent[v] == -1 || candidate < cost[v]) {
                        cost[v] = candidate;
                        parent[v] = u;
                        queue.push(v, candidate + distance(grid, v, goal));
                    }
                }
            }
        }
        if (!done[goal]) {
            return new AStarResult(new ArrayList<>(), 0.0, expanded);
        }
        List<Integer> path = new ArrayList<>();
        path.add(goal);
        while (path.get(path.size() - 1) != start) {
            path.add(parent[path.get(path.size() - 1)]);
        }
        Collections.reverse(path);
        return new AStarResult(path, cost[goal], expanded);
    }

    /** Run A* without recording it, and draw its path on a second copy of the map. */
    static void compare(TracedGrid grid, TracedGrid aStarGrid, Tracer t, int start, int goal) {
        t.pause();
        AStarResult found = aStar(grid, t, start, goal);
        t.resume();
        aStarGrid.markCell(goal, "target");
        for (int cell : found.path()) {
            aStarGrid.markCell(cell, "path");
        }
        t.set("A* length", found.length());
        t.note("A* with the same eight steps can only turn at 45 or 90 degrees. It expanded " + found.expanded() + " cells");
    }

    public static void run(Json input, Tracer t) {
        t.legend("pivot", "Turning point");
        TracedGrid grid = t.grid("map", input.get("grid"));
        Json s = input.get("start");
        Json g = input.get("goal");
        int start = grid.cell(s.get(0).asInt(), s.get(1).asInt());
        int goal = grid.cell(g.get(0).asInt(), g.get(1).asInt());
        if (!thetaStar(grid, t, start, goal).isEmpty()) {
            compare(grid, t.grid("a-star", input.get("grid")), t, start, goal);
        }
    }
}

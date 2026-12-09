// Jump point search: A* on a uniform grid that skips over the cells where every best path looks the same.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPriorityQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

public final class JumpPointSearch {
    private static final int STRAIGHT = 10; // the cost of one step
    private static final int DIAGONAL = 14; // close to 10·√2

    /** The four straight steps, then the diagonals. */
    private static final int[][] COMPASS = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}, {-1, 1}, {1, 1}, {1, -1}, {-1, -1}};

    private final TracedGrid grid;
    private final Tracer t;
    private final int goal;
    private final boolean[] shown; // cells that already have a colour: scanned, queued or the goal
    private final boolean[] explained = new boolean[2]; // whether a straight and a diagonal jump point have been explained yet
    private int scanned; // how many cells the scans have passed over
    private int expanded; // how many cells have been taken off the queue and expanded

    /** One search on one grid, with the cells it has shown so far. */
    private JumpPointSearch(TracedGrid grid, Tracer t, int goal) {
        this.grid = grid;
        this.t = t;
        this.goal = goal;
        this.shown = new boolean[grid.size()];
        this.shown[goal] = true;
    }

    private static String compassName(int dr, int dc) {
        String vertical = new String[] {"north", "", "south"}[dr + 1];
        String horizontal = new String[] {"west", "", "east"}[dc + 1];
        return vertical + (!vertical.isEmpty() && !horizontal.isEmpty() ? "-" : "") + horizontal;
    }

    /** The cost from a to b if there were no walls: diagonal steps while both coordinates differ, straight ones after. */
    private static int octile(TracedGrid grid, int a, int b) {
        int rows = Math.abs(grid.row(a) - grid.row(b));
        int cols = Math.abs(grid.col(a) - grid.col(b));
        return STRAIGHT * Math.max(rows, cols) + (DIAGONAL - STRAIGHT) * Math.min(rows, cols);
    }

    private static boolean isOpen(TracedGrid grid, int r, int c) {
        return 0 <= r && r < grid.rows() && 0 <= c && c < grid.cols() && !grid.isWall(r, c);
    }

    /**
     * Whether a step from (r, c) in direction (dr, dc) is allowed. A diagonal step may not cut a corner:
     * both cells it passes between must be open.
     */
    private static boolean canStep(TracedGrid grid, int r, int c, int dr, int dc) {
        return isOpen(grid, r + dr, c + dc) && isOpen(grid, r + dr, c) && isOpen(grid, r, c + dc);
    }

    /**
     * After a straight step (dr, dc) into (r, c): must the cell beside it, on the given side (1 or -1), be
     * reached through here? It must if it is open and the cell behind it is a wall: then nothing could step
     * to it diagonally from the cell we came from.
     */
    private static boolean forced(TracedGrid grid, int r, int c, int dr, int dc, int side) {
        int besideR = r + side * dc;
        int besideC = c + side * dr;
        return isOpen(grid, besideR, besideC) && !isOpen(grid, besideR - dr, besideC - dc);
    }

    /** Return the cells of a cheapest path from start to the goal, or an empty list if there is none. */
    private List<Integer> search(int start) {
        int[] cost = new int[grid.size()];
        Arrays.fill(cost, -1);
        int[] parent = new int[grid.size()];
        Arrays.fill(parent, -1);
        boolean[] done = new boolean[grid.size()];
        TracedPriorityQueue openSet = t.priorityQueue("open", "grid");

        grid.markCell(goal, "target");
        cost[start] = 0;
        shown[start] = true;
        grid.setCell(start, 0);
        grid.markCell(start, "frontier");
        openSet.push(start, octile(grid, start, goal));

        while (!openSet.isEmpty()) {
            int u = openSet.pop();
            if (done[u]) {
                continue; // a stale entry: u was expanded earlier at a lower cost
            }
            done[u] = true;
            expanded += 1;
            t.set("expanded", expanded);
            grid.markCell(u, "active");
            if (u == goal) {
                break;
            }
            for (int[] d : directions(u, parent[u])) {
                int dr = d[0];
                int dc = d[1];
                t.set("scan", compassName(dr, dc));
                int v = jump(grid.row(u), grid.col(u), dr, dc);
                if (v == -1 || done[v]) {
                    continue;
                }
                explain(v, dr, dc);
                int candidate = cost[u] + octile(grid, u, v);
                if (cost[v] == -1 || candidate < cost[v]) {
                    cost[v] = candidate;
                    parent[v] = u;
                    shown[v] = true;
                    grid.setCell(v, candidate);
                    grid.markCell(v, "frontier");
                    openSet.push(v, candidate + octile(grid, v, goal));
                }
            }
            grid.markCell(u, "done");
        }

        if (!done[goal]) {
            t.note("The open set is empty: there is no route to the goal");
            return new ArrayList<>();
        }
        t.set("path cost", cost[goal]);
        return markPath(parent);
    }

    /**
     * Scan from (r, c) in direction (dr, dc) and return the first jump point, or -1 if the scan ends at a wall.
     * A jump point is the goal, a cell with a forced neighbour, or a cell on a diagonal from which a straight
     * scan finds one of those.
     */
    private int jump(int r, int c, int dr, int dc) {
        while (canStep(grid, r, c, dr, dc)) {
            r += dr;
            c += dc;
            int cell = grid.cell(r, c);
            if (cell == goal) {
                return cell;
            }
            if (dr == 0 || dc == 0) {
                if (forced(grid, r, c, dr, dc, 1) || forced(grid, r, c, dr, dc, -1)) {
                    return cell;
                }
            } else if (jump(r, c, dr, 0) != -1) {
                return cell;
            } else if (jump(r, c, 0, dc) != -1) {
                return cell;
            }
            passOver(cell);
        }
        return -1;
    }

    /** Show that a scan went through a cell without stopping: it never enters the queue from this direction. */
    private void passOver(int cell) {
        if (!shown[cell]) {
            shown[cell] = true;
            scanned += 1;
            grid.markCell(cell, "visited");
        }
    }

    /**
     * The directions worth scanning from a cell, given the jump point it was reached from. Every other
     * direction leads to cells that are reached at least as cheaply without passing through this cell.
     */
    private List<int[]> directions(int cell, int parent) {
        if (parent == -1) {
            return Arrays.asList(COMPASS);
        }
        int r = grid.row(cell);
        int c = grid.col(cell);
        int dr = Integer.signum(r - grid.row(parent));
        int dc = Integer.signum(c - grid.col(parent));
        List<int[]> result = new ArrayList<>();
        if (dr != 0 && dc != 0) {
            result.add(new int[] {dr, 0});
            result.add(new int[] {0, dc});
            result.add(new int[] {dr, dc});
            return result;
        }
        result.add(new int[] {dr, dc});
        for (int side : new int[] {1, -1}) {
            if (forced(grid, r, c, dr, dc, side)) {
                result.add(new int[] {side * dc, side * dr});
                result.add(new int[] {dr + side * dc, dc + side * dr});
            }
        }
        return result;
    }

    /** Say why a scan stopped at v, the first time a straight scan stops and the first time a diagonal one does. */
    private void explain(int v, int dr, int dc) {
        int kind = dr == 0 || dc == 0 ? 0 : 1;
        if (v == goal || explained[kind]) {
            return;
        }
        explained[kind] = true;
        String where = "(" + grid.row(v) + ", " + grid.col(v) + ")";
        if (kind == 0) {
            t.note("The scan stops at " + where + ": a wall hides the cell beside it from the cells behind, "
                    + "so a best path to that cell may have to turn here");
        } else {
            t.note("The diagonal scan stops at " + where + ": a straight scan from it reaches the goal or a cell "
                    + "where a path may turn, so a best path may leave the diagonal here");
        }
    }

    /** Walk back from the goal through the jump points, filling in the cells between them. */
    private List<Integer> markPath(int[] parent) {
        List<Integer> path = new ArrayList<>();
        path.add(goal);
        int cell = goal;
        while (parent[cell] != -1) {
            int previous = parent[cell];
            int r = grid.row(cell);
            int c = grid.col(cell);
            int dr = Integer.signum(grid.row(previous) - r);
            int dc = Integer.signum(grid.col(previous) - c);
            while (cell != previous) {
                r += dr;
                c += dc;
                cell = grid.cell(r, c);
                path.add(cell);
            }
        }
        Collections.reverse(path);
        for (int step : path) {
            grid.markCell(step, "path");
        }
        return path;
    }

    /**
     * How many cells plain A* takes off its queue on the same map, with the same costs and the same estimate.
     * It uses one of the tracer's queues so that ties are broken the same way in every language.
     */
    private static int aStarExpansions(TracedGrid grid, Tracer t, int start, int goal) {
        int[] cost = new int[grid.size()];
        Arrays.fill(cost, -1);
        boolean[] done = new boolean[grid.size()];
        TracedPriorityQueue queue = t.priorityQueue("a-star");
        cost[start] = 0;
        queue.push(start, octile(grid, start, goal));
        int expanded = 0;
        while (!queue.isEmpty()) {
            int u = queue.pop();
            if (done[u]) {
                continue;
            }
            done[u] = true;
            expanded += 1;
            if (u == goal) {
                break;
            }
            int r = grid.row(u);
            int c = grid.col(u);
            for (int[] d : COMPASS) {
                if (canStep(grid, r, c, d[0], d[1])) {
                    int v = grid.cell(r + d[0], c + d[1]);
                    int candidate = cost[u] + (d[0] == 0 || d[1] == 0 ? STRAIGHT : DIAGONAL);
                    if (cost[v] == -1 || candidate < cost[v]) {
                        cost[v] = candidate;
                        queue.push(v, candidate + octile(grid, v, goal));
                    }
                }
            }
        }
        return expanded;
    }

    /**
     * Return the cells of a cheapest path from start to goal, or an empty list if there is none.
     * Steps go to any of the eight neighbours; a diagonal step may not cut a corner.
     */
    public static List<Integer> findPath(TracedGrid grid, Tracer t, int start, int goal) {
        JumpPointSearch search = new JumpPointSearch(grid, t, goal);
        List<Integer> path = search.search(start);
        t.pause(); // the comparison is not part of the search: run it without recording
        int plain = aStarExpansions(grid, t, start, goal);
        t.resume();
        t.note("Jump point search took " + search.expanded + " cells off its queue and scanned " + search.scanned
                + ". A* on the same map takes " + plain + " cells off its queue");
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

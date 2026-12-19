// Crowd pathfinding with a flow field, and the funnel algorithm that straightens a path through cells.
//
// When many agents head for the same goal, search once, backwards from the goal: a breadth-first search over
// the grid gives every open cell its distance to the goal, and each cell then points to the neighbour that is
// one step nearer. That field of arrows is the flow field; every agent, wherever it stands, just follows the
// arrow under it. Searching from each agent with A* instead costs a search per agent. A path through cells
// still turns only at right angles; the funnel algorithm pulls it tight, like a string, into the shortest line
// that stays inside the cells it passes through.
package topics.graphs;

import algoviz.Json;
import algoviz.PlotOptions;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.List;

public final class FlowFieldPathfinding {
    private FlowFieldPathfinding() {}

    private static final int[][] STEPS = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}}; // up, right, down, left: the tie order
    private static final String[] ARROWS = {"↑", "→", "↓", "←"};
    private static final int SHARP = 3; // field samples along each side of a cell, so that cells show as blocks

    /** Breadth-first search from the goal. Returns each cell's number of steps to the goal (-1 if none). */
    public static int[][] distances(List<String> cells, int[] goal, TracedGrid cost) {
        int rows = cells.size();
        int cols = cells.get(0).length();
        int[][] dist = new int[rows][cols];
        for (int[] row : dist) {
            java.util.Arrays.fill(row, -1);
        }
        dist[goal[0]][goal[1]] = 0;
        cost.set(goal[0], goal[1], 0);
        ArrayDeque<int[]> queue = new ArrayDeque<>();
        queue.add(goal);
        while (!queue.isEmpty()) {
            int[] at = queue.poll();
            for (int[] step : STEPS) {
                int nr = at[0] + step[0];
                int nc = at[1] + step[1];
                if (0 <= nr && nr < rows && 0 <= nc && nc < cols && cells.get(nr).charAt(nc) != '#' && dist[nr][nc] < 0) {
                    dist[nr][nc] = dist[at[0]][at[1]] + 1;
                    cost.set(nr, nc, dist[nr][nc]);
                    queue.add(new int[] {nr, nc});
                }
            }
        }
        return dist;
    }

    /** Point every reachable cell at its nearest neighbour. Returns the step index for each cell (-1 for none). */
    public static int[][] flow(int[][] dist, TracedGrid cost) {
        int rows = dist.length;
        int cols = dist[0].length;
        int[][] arrow = new int[rows][cols];
        for (int r = 0; r < rows; r++) {
            for (int c = 0; c < cols; c++) {
                arrow[r][c] = -1;
                if (dist[r][c] <= 0) {
                    continue; // a wall, an unreachable cell or the goal itself
                }
                for (int k = 0; k < STEPS.length; k++) { // the first neighbour one step nearer the goal
                    int nr = r + STEPS[k][0];
                    int nc = c + STEPS[k][1];
                    if (0 <= nr && nr < rows && 0 <= nc && nc < cols && dist[nr][nc] == dist[r][c] - 1) {
                        arrow[r][c] = k;
                        break;
                    }
                }
                cost.setText(r, c, ARROWS[arrow[r][c]]);
            }
        }
        return arrow;
    }

    /**
     * A* from start to goal with the Manhattan distance as the estimate. Returns how many cells it expanded.
     * The open cell with the least f = g + h goes next; ties go to the smaller h, then to the earlier cell.
     */
    public static int aStar(List<String> cells, int[] start, int[] goal) {
        int rows = cells.size();
        int cols = cells.get(0).length();
        int[][] g = new int[rows][cols];
        for (int[] row : g) {
            java.util.Arrays.fill(row, -1);
        }
        boolean[][] closed = new boolean[rows][cols];
        g[start[0]][start[1]] = 0;
        List<int[]> frontier = new ArrayList<>();
        frontier.add(start);
        int expanded = 0;
        while (!frontier.isEmpty()) {
            int pick = 0;
            for (int i = 1; i < frontier.size(); i++) {
                if (better(frontier.get(i), frontier.get(pick), g, goal)) {
                    pick = i;
                }
            }
            int[] at = frontier.remove(pick);
            int r = at[0];
            int c = at[1];
            if (closed[r][c]) {
                continue;
            }
            closed[r][c] = true;
            expanded++;
            if (r == goal[0] && c == goal[1]) {
                break;
            }
            for (int[] step : STEPS) {
                int nr = r + step[0];
                int nc = c + step[1];
                if (0 <= nr && nr < rows && 0 <= nc && nc < cols && cells.get(nr).charAt(nc) != '#' && !closed[nr][nc]) {
                    if (g[nr][nc] < 0 || g[r][c] + 1 < g[nr][nc]) {
                        g[nr][nc] = g[r][c] + 1;
                        frontier.add(new int[] {nr, nc});
                    }
                }
            }
        }
        return expanded;
    }

    /** Whether open cell a goes before open cell b in A*. */
    private static boolean better(int[] a, int[] b, int[][] g, int[] goal) {
        int ha = Math.abs(a[0] - goal[0]) + Math.abs(a[1] - goal[1]);
        int hb = Math.abs(b[0] - goal[0]) + Math.abs(b[1] - goal[1]);
        int fa = g[a[0]][a[1]] + ha;
        int fb = g[b[0]][b[1]] + hb;
        if (fa != fb) {
            return fa < fb;
        }
        if (ha != hb) {
            return ha < hb;
        }
        return a[0] != b[0] ? a[0] < b[0] : a[1] < b[1];
    }

    /** Twice the signed area of triangle a, b, c: positive when c is to the left of a -> b. */
    private static double area2(double[] a, double[] b, double[] c) {
        return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
    }

    private static boolean same(double[] a, double[] b) {
        return a[0] == b[0] && a[1] == b[1];
    }

    /**
     * The edge shared by each pair of neighbouring cells on the route, as (left, right) seen walking forward.
     * A cell (r, c) is the unit square centred on (c, rows - 1 - r); the route's ends are portals of one point.
     */
    public static List<double[][]> portals(List<int[]> route, int rows) {
        double[] first = {route.get(0)[1], rows - 1 - route.get(0)[0]};
        List<double[][]> edges = new ArrayList<>();
        edges.add(new double[][] {first, first});
        for (int k = 0; k + 1 < route.size(); k++) {
            int r = route.get(k)[0];
            int c = route.get(k)[1];
            int nr = route.get(k + 1)[0];
            int nc = route.get(k + 1)[1];
            double x = c;
            double y = rows - 1 - r;
            int dx = nc - c;
            int dy = r - nr; // the step, with y pointing up
            double mx = x + dx * 0.5;
            double my = y + dy * 0.5; // the middle of the shared edge
            // The left end is a quarter turn anticlockwise from the step, the right end a quarter turn clockwise.
            edges.add(new double[][] {{mx - dy * 0.5, my + dx * 0.5}, {mx + dy * 0.5, my - dx * 0.5}});
        }
        int[] end = route.get(route.size() - 1);
        double[] last = {end[1], rows - 1 - end[0]};
        edges.add(new double[][] {last, last});
        return edges;
    }

    /**
     * The simple stupid funnel algorithm: keep a funnel from the apex to the left and right sides of the gates
     * passed so far; narrow it gate by gate; when one side crosses the other, its end is a corner of the path.
     */
    public static List<double[]> funnel(List<double[][]> gates, TracedPlane crowd) {
        double[] apex = gates.get(0)[0];
        double[] left = apex;
        double[] right = apex;
        int apexAt = 0;
        int leftAt = 0;
        int rightAt = 0;
        List<double[]> corners = new ArrayList<>();
        corners.add(apex);
        crowd.path("taut path", corners, false, "path");
        int i = 1;
        while (i < gates.size()) {
            double[] newLeft = gates.get(i)[0];
            double[] newRight = gates.get(i)[1];
            if (area2(apex, right, newRight) >= 0.0) { // the right side can swing in (or stay)
                if (same(apex, right) || area2(apex, left, newRight) < 0.0) {
                    right = newRight;
                    rightAt = i;
                } else { // it would cross the left side: the left end is a corner
                    turn(corners, left, crowd);
                    apex = left;
                    right = left;
                    apexAt = leftAt;
                    rightAt = leftAt;
                    i = apexAt + 1;
                    continue;
                }
            }
            if (area2(apex, left, newLeft) <= 0.0) { // the left side can swing in (or stay)
                if (same(apex, left) || area2(apex, right, newLeft) > 0.0) {
                    left = newLeft;
                    leftAt = i;
                } else { // it would cross the right side: the right end is a corner
                    turn(corners, right, crowd);
                    apex = right;
                    left = right;
                    apexAt = rightAt;
                    leftAt = rightAt;
                    i = apexAt + 1;
                    continue;
                }
            }
            crowd.path("funnel", List.of(left, apex, right), false, "frontier");
            i++;
        }
        crowd.path("funnel", List.of(), false, null);
        turn(corners, gates.get(gates.size() - 1)[0], crowd);
        return corners;
    }

    /** Add a point to the taut path, unless it adds nothing: a repeat, or a point straight on from the last. */
    private static void turn(List<double[]> corners, double[] p, TracedPlane crowd) {
        if (same(p, corners.get(corners.size() - 1))) {
            return;
        }
        if (corners.size() >= 2 && area2(corners.get(corners.size() - 2), corners.get(corners.size() - 1), p) == 0.0) {
            corners.set(corners.size() - 1, p);
            crowd.path("taut path", corners, false, "path");
        } else {
            corners.add(p);
            crowd.extend("taut path", p[0], p[1]);
        }
    }

    /** The length of a path, with square roots by Newton's method. */
    private static double length(List<double[]> points) {
        double total = 0.0;
        for (int k = 0; k + 1 < points.size(); k++) {
            double[] a = points.get(k);
            double[] b = points.get(k + 1);
            total += squareRoot((b[0] - a[0]) * (b[0] - a[0]) + (b[1] - a[1]) * (b[1] - a[1]));
        }
        return total;
    }

    /** Newton's method from above: each step lands nearer the root, until it stops getting smaller. */
    public static double squareRoot(double x) {
        if (x <= 0.0) {
            return 0.0;
        }
        double r = x > 1.0 ? x : 1.0;
        while (true) {
            double next = 0.5 * (r + x / r);
            if (next >= r) {
                return r;
            }
            r = next;
        }
    }

    /** The number to one decimal place, written the same way in every language. */
    private static String decimal(double value) {
        int tenths = (int) (value * 10.0 + 0.5);
        return (tenths / 10) + "." + (tenths % 10);
    }

    private static double[] pt(double x, double y) {
        return new double[] {x, y};
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "Goal");
        t.legend("frontier", "Funnel");
        t.legend("path", "Taut path");
        t.legend("visited", "Cells walked");
        t.legend("rejected", "Wall");
        List<String> cells = new ArrayList<>();
        for (Json row : input.get("map").asList()) {
            cells.add(row.asString());
        }
        int rows = cells.size();
        int cols = cells.get(0).length();
        int[] goal = {0, 0};
        for (int r = rows - 1; r >= 0; r--) {
            for (int c = cols - 1; c >= 0; c--) {
                if (cells.get(r).charAt(c) == 'G') {
                    goal = new int[] {r, c};
                }
            }
        }
        List<String> names = new ArrayList<>();
        List<int[]> agents = new ArrayList<>();
        for (char name : "ABCDEF".toCharArray()) {
            for (int r = 0; r < rows; r++) {
                for (int c = 0; c < cols; c++) {
                    if (cells.get(r).charAt(c) == name) {
                        names.add(String.valueOf(name));
                        agents.add(new int[] {r, c});
                    }
                }
            }
        }
        TracedGrid cost = t.grid("cost", Json.parse("{\"cells\":" + quoted(cells) + "}"));
        TracedPlane crowd = t.plane("crowd", Json.parse("{\"x_min\":-0.5,\"x_max\":" + (cols - 0.5)
                + ",\"y_min\":-0.5,\"y_max\":" + (rows - 0.5) + "}"));
        for (int r = 0; r < rows; r++) { // each run of wall cells along a row is one shaded rectangle
            int c = 0;
            while (c < cols) {
                if (cells.get(r).charAt(c) != '#') {
                    c++;
                    continue;
                }
                int end = c;
                while (end + 1 < cols && cells.get(r).charAt(end + 1) == '#') {
                    end++;
                }
                double y = rows - 1 - r;
                crowd.path("wall " + (r + 1) + "." + (c + 1), List.of(pt(c - 0.5, y - 0.5), pt(end + 0.5, y - 0.5),
                        pt(end + 0.5, y + 0.5), pt(c - 0.5, y + 0.5)), true, "rejected", true);
                c = end + 1;
            }
        }
        int goalDot = crowd.add(goal[1], rows - 1 - goal[0], "goal", "diamond");
        crowd.mark(goalDot, "target");
        List<Integer> dots = new ArrayList<>();
        for (int k = 0; k < agents.size(); k++) {
            dots.add(crowd.add(agents.get(k)[1], rows - 1 - agents.get(k)[0], names.get(k), "dot"));
        }
        cost.mark(goal[0], goal[1], "target");

        t.note("One breadth-first search, outwards from the goal, gives every cell its distance to the goal");
        int[][] dist = distances(cells, goal, cost);
        int searched = 0;
        for (int[] row : dist) {
            for (int d : row) {
                if (d >= 0) {
                    searched++;
                }
            }
        }
        crowd.setField(SHARP * cols, SHARP * rows,
                (x, y) -> dist[rows - 1 - Math.min(rows - 1, (int) (y + 0.5))][Math.min(cols - 1, (int) (x + 0.5))], false);
        t.note("Each cell points to its nearest neighbour: the flow field");
        int[][] arrow = flow(dist, cost);

        t.note("Every agent follows the arrow under it, all at once");
        List<int[]> where = new ArrayList<>();
        for (int[] agent : agents) {
            where.add(agent.clone());
        }
        List<int[]> route = new ArrayList<>();
        route.add(where.get(0));
        boolean moving = true;
        int tick = 0;
        while (moving) {
            moving = false;
            tick++;
            for (int k = 0; k < agents.size(); k++) {
                int r = where.get(k)[0];
                int c = where.get(k)[1];
                if (dist[r][c] > 0) {
                    int dr = STEPS[arrow[r][c]][0];
                    int dc = STEPS[arrow[r][c]][1];
                    where.set(k, new int[] {r + dr, c + dc});
                    crowd.move(dots.get(k), c + dc, rows - 1 - (r + dr));
                    moving = true;
                    if (k == 0) {
                        route.add(where.get(k));
                    }
                }
            }
            t.set("tick", tick);
        }

        TracedPlot chart = t.plot("cells searched", List.of("A* for each agent"), "agents", "cells",
                new PlotOptions().steps("A* for each agent"));
        chart.reference("one flow field", searched);
        int total = 0;
        chart.add("A* for each agent", 0, 0);
        for (int k = 0; k < agents.size(); k++) {
            total += aStar(cells, agents.get(k), goal);
            chart.add("A* for each agent", k + 1, total);
        }
        t.set("flow field cells", searched);
        t.set("A* cells", total);

        t.note("Agent " + names.get(0) + " walked " + (route.size() - 1) + " steps along cell centres; pull that path tight");
        List<double[]> centres = new ArrayList<>();
        for (int[] cell : route) {
            centres.add(pt(cell[1], rows - 1 - cell[0]));
        }
        crowd.path("cells walked", centres, false, "visited");
        List<double[]> corners = funnel(portals(route, rows), crowd);
        int bends = corners.size() - 2;
        t.note("Taut path: " + bends + (bends == 1 ? " corner, " : " corners, ") + decimal(length(corners))
                + " long instead of " + (route.size() - 1));
    }

    private static String quoted(List<String> rows) {
        List<String> out = new ArrayList<>();
        for (String row : rows) {
            out.add("\"" + row + "\"");
        }
        return "[" + String.join(",", out) + "]";
    }
}

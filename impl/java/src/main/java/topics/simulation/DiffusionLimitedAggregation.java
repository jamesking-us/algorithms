// Diffusion-limited aggregation: random walkers that stick to a growing cluster build a branching tree.
//
// Start with a seed. Release a walker at a random cell on the edge of the grid and let it step to a random
// neighbouring cell until it lands next to the cluster; there it sticks (with some probability; otherwise it
// walks on) and becomes part of the cluster. A walker that steps off the grid is lost. Tips of the cluster catch
// walkers before they can reach the fjords between the branches, so the tips grow fastest.
package topics.simulation;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class DiffusionLimitedAggregation {
    private DiffusionLimitedAggregation() {}

    private static final int[][] STEPS = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};

    /** The cells {r, c} on the edge of the grid, clockwise from the top left corner. */
    static List<int[]> border(int rows, int cols) {
        List<int[]> cells = new ArrayList<>();
        for (int c = 0; c < cols; c++) cells.add(new int[] {0, c});
        for (int r = 1; r < rows; r++) cells.add(new int[] {r, cols - 1});
        if (rows > 1) {
            for (int c = cols - 2; c >= 0; c--) cells.add(new int[] {rows - 1, c});
        }
        if (cols > 1) {
            for (int r = rows - 2; r > 0; r--) cells.add(new int[] {r, 0});
        }
        return cells;
    }

    /** Whether a cell next to (r, c) belongs to the cluster. */
    static boolean touches(boolean[][] stuck, int r, int c) {
        for (int[] step : STEPS) {
            int rr = r + step[0];
            int cc = c + step[1];
            if (0 <= rr && rr < stuck.length && 0 <= cc && cc < stuck[0].length && stuck[rr][cc]) {
                return true;
            }
        }
        return false;
    }

    /** Follow one walker from start. Returns {r, c, steps} where it stuck, or null if it was lost. */
    static int[] walk(TracedGrid grid, boolean[][] stuck, int[] start, double stickiness, Prng prng) {
        int r = start[0];
        int c = start[1];
        int steps = 0;
        grid.mark(r, c, "active");
        while (true) {
            if (touches(stuck, r, c) && (stickiness >= 1.0 || prng.nextDouble() < stickiness)) {
                return new int[] {r, c, steps};
            }
            int[] step = STEPS[prng.nextInt(4)];
            steps++;
            int rr = r + step[0];
            int cc = c + step[1];
            if (0 <= rr && rr < grid.rows() && 0 <= cc && cc < grid.cols() && stuck[rr][cc]) {
                continue; // the cluster is solid: the walker stays where it is
            }
            grid.mark(r, c, "idle");
            r = rr;
            c = cc;
            if (!(0 <= r && r < grid.rows() && 0 <= c && c < grid.cols())) {
                return null;
            }
            grid.mark(r, c, "active");
        }
    }

    /**
     * Grow the cluster from the seeds, releasing walkers from random cells of {@code release}, until {@code particles}
     * walkers have stuck or one sticks on a release cell. Only the first {@code detailed} walkers are followed step by
     * step; after that only where each one sticks is shown.
     */
    static boolean[][] aggregate(TracedGrid grid, Tracer t, List<int[]> seeds, List<int[]> release, int particles,
                                 double stickiness, int detailed, Prng prng) {
        boolean[][] stuck = new boolean[grid.rows()][grid.cols()];
        for (int[] seed : seeds) {
            stuck[seed[0]][seed[1]] = true;
            grid.mark(seed[0], seed[1], "pivot");
        }
        int released = 0;
        int count = 0;
        while (count < particles) {
            if (released == detailed) {
                t.note("From here on only where each walker sticks is shown; the walks themselves are skipped.");
            }
            if (released >= detailed) {
                t.pause();
            }
            released++;
            int[] end = walk(grid, stuck, release.get(prng.nextInt(release.size())), stickiness, prng);
            if (end == null) { // lost off the edge
                t.set("walkers released", released); // not shown while paused
                t.resume();
                continue;
            }
            t.resume();
            t.set("walkers released", released);
            stuck[end[0]][end[1]] = true;
            count++;
            grid.set(end[0], end[1], count);
            grid.mark(end[0], end[1], "done");
            t.set("stuck", count);
            t.set("steps", end[2]);
            if (release.stream().anyMatch(cell -> cell[0] == end[0] && cell[1] == end[1])) {
                t.note("The cluster has reached the cells where walkers start: from now on they would stick at once. Stop.");
                break;
            }
        }
        return stuck;
    }

    public static void run(Json input, Tracer t) {
        t.legend("pivot", "Seed");
        t.legend("done", "Stuck: part of the cluster");
        t.legend("active", "Walker");
        int rows = input.get("rows").asInt();
        int cols = input.get("cols").asInt();
        String row = "\"" + ".".repeat(cols) + "\"";
        TracedGrid grid = t.grid("world",
                Json.parse("{\"cells\": [" + String.join(", ", Collections.nCopies(rows, row)) + "]}"));
        List<int[]> seeds = new ArrayList<>();
        List<int[]> release = new ArrayList<>();
        if (input.get("seed").asString().equals("centre")) { // walkers start anywhere on the edge
            seeds.add(new int[] {rows / 2, cols / 2});
            release = border(rows, cols);
        } else { // the bottom row, like frost growing on a window ledge; walkers start on the top row
            for (int c = 0; c < cols; c++) {
                seeds.add(new int[] {rows - 1, c});
                release.add(new int[] {0, c});
            }
        }
        aggregate(grid, t, seeds, release, input.get("particles").asInt(), input.get("stickiness").asDouble(),
                input.get("detailed").asInt(), new Prng(input.get("random").asLong()));
    }
}

// Wave function collapse: fill a grid with tiles so that every pair of neighbours is allowed by the rules.
//
// Every cell starts with every tile possible; the grid shows how many are left. Repeatedly collapse the
// undecided cell with the fewest possibilities (ties broken at random) to one tile, chosen at random in
// proportion to the tile weights, then propagate: a neighbour keeps only the tiles that some remaining tile of
// the changed cell allows next to it, and every cell that loses a tile passes the change on. If a cell is left
// with no tile at all, that is a contradiction: start again.
package topics.simulation;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Deque;
import java.util.List;

public final class WaveFunctionCollapse {
    private WaveFunctionCollapse() {}

    private static final String[] TILE_STATES = {"tree", "frontier", "done", "rejected", "pivot", "visited"};
    private static final int[][] STEPS = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};

    /** The number of tiles in a set of options (one bit per tile). */
    static int count(int options) {
        return Integer.bitCount(options);
    }

    /** The highest tile in a set of options: the only one, for a decided cell. */
    static int highest(int options) {
        return 31 - Integer.numberOfLeadingZeros(options);
    }

    /** One of the options, at random in proportion to its weight. */
    static int choose(int options, int[] weights, Prng prng) {
        int total = 0;
        for (int tile = 0; tile < weights.length; tile++) {
            if ((options >> tile & 1) != 0) {
                total += weights[tile];
            }
        }
        int x = prng.nextInt(total);
        for (int tile = 0; tile < weights.length; tile++) {
            if ((options >> tile & 1) != 0) {
                if (x < weights[tile]) {
                    return tile;
                }
                x -= weights[tile];
            }
        }
        throw new IllegalStateException("unreachable");
    }

    /** An undecided cell {r, c} with the fewest options, at random among the ties; null when every cell is decided. */
    static int[] lowest(int[][] possible, Prng prng) {
        int best = 0;
        List<int[]> ties = new ArrayList<>();
        for (int r = 0; r < possible.length; r++) {
            for (int c = 0; c < possible[r].length; c++) {
                int k = count(possible[r][c]);
                if (k > 1 && (ties.isEmpty() || k < best)) {
                    best = k;
                    ties.clear();
                    ties.add(new int[] {r, c});
                } else if (k > 1 && k == best) {
                    ties.add(new int[] {r, c});
                }
            }
        }
        return ties.isEmpty() ? null : ties.get(prng.nextInt(ties.size()));
    }

    /** Write the number of options; a decided cell takes its tile's colour, an empty one the contradiction's. */
    static void show(TracedGrid world, int r, int c, int options) {
        int k = count(options);
        world.set(r, c, k);
        if (k == 1) {
            world.mark(r, c, TILE_STATES[highest(options)]);
        } else if (k == 0) {
            world.mark(r, c, "path");
        }
    }

    /** Spread the change at (r, c) to its neighbours, and theirs. False on a contradiction. */
    static boolean propagate(TracedGrid world, int[][] possible, int[] allowed, int r, int c) {
        Deque<int[]> stack = new ArrayDeque<>();
        stack.push(new int[] {r, c});
        while (!stack.isEmpty()) {
            int[] cell = stack.pop();
            r = cell[0];
            c = cell[1];
            int support = 0; // every tile that some remaining tile of (r, c) allows next to it
            for (int tile = 0; tile < allowed.length; tile++) {
                if ((possible[r][c] >> tile & 1) != 0) {
                    support |= allowed[tile];
                }
            }
            for (int[] step : STEPS) {
                int rr = r + step[0];
                int cc = c + step[1];
                if (0 <= rr && rr < world.rows() && 0 <= cc && cc < world.cols()) {
                    int narrowed = possible[rr][cc] & support;
                    if (narrowed != possible[rr][cc]) {
                        possible[rr][cc] = narrowed;
                        show(world, rr, cc, narrowed);
                        if (narrowed == 0) {
                            return false;
                        }
                        stack.push(new int[] {rr, cc});
                    }
                }
            }
        }
        return true;
    }

    /** Fill the grid; start over after a contradiction. Returns the tile of every cell. */
    static int[][] waveFunctionCollapse(TracedGrid world, Tracer t, int[] allowed, int[] weights, Prng prng) {
        int full = (1 << weights.length) - 1;
        int[][] possible = new int[world.rows()][world.cols()];
        for (int[] row : possible) {
            Arrays.fill(row, full);
        }
        int attempt = 1;
        t.set("attempt", attempt);
        while (true) {
            int[] cell = lowest(possible, prng);
            if (cell == null) {
                int[][] result = new int[world.rows()][world.cols()];
                for (int r = 0; r < world.rows(); r++) {
                    for (int c = 0; c < world.cols(); c++) {
                        result[r][c] = highest(possible[r][c]);
                    }
                }
                return result;
            }
            int row = cell[0];
            int col = cell[1];
            world.mark(row, col, "active");
            possible[row][col] = 1 << choose(possible[row][col], weights, prng);
            show(world, row, col, possible[row][col]);
            if (!propagate(world, possible, allowed, row, col)) {
                t.note("Contradiction: a cell has no tile left. Wave function collapse does not backtrack: clear the grid and start again.");
                for (int r = 0; r < world.rows(); r++) {
                    for (int c = 0; c < world.cols(); c++) {
                        if (possible[r][c] != full) {
                            world.set(r, c, weights.length);
                            world.mark(r, c, "idle");
                            possible[r][c] = full;
                        }
                    }
                }
                attempt++;
                t.set("attempt", attempt);
            }
        }
    }

    public static void run(Json input, Tracer t) {
        List<String> tiles = new ArrayList<>();
        for (Json name : input.get("tiles").asList()) {
            tiles.add(name.asString());
        }
        int n = tiles.size();
        int[] allowed = new int[n]; // allowed[a]: the tiles that may sit next to tile a, one bit each
        for (Json pair : input.get("neighbours").asList()) {
            int a = tiles.indexOf(pair.asList().get(0).asString());
            int b = tiles.indexOf(pair.asList().get(1).asString());
            allowed[a] |= 1 << b;
            allowed[b] |= 1 << a;
        }
        t.legend("active", "Collapsing");
        for (int k = 0; k < n; k++) {
            String name = tiles.get(k);
            t.legend(TILE_STATES[k], Character.toUpperCase(name.charAt(0)) + name.substring(1));
        }
        t.legend("path", "Contradiction: no tile fits");
        List<String> rules = new ArrayList<>();
        List<String> labels = new ArrayList<>();
        for (int a = 0; a < n; a++) {
            List<String> row = new ArrayList<>();
            for (int b = 0; b < n; b++) {
                row.add(Integer.toString(allowed[a] >> b & 1));
            }
            rules.add("[" + String.join(", ", row) + "]");
            labels.add("\"" + tiles.get(a) + "\""); // tile names are plain words
        }
        String names = "[" + String.join(", ", labels) + "]";
        // 1: the two tiles may be neighbours
        t.grid("rules", Json.parse("{\"values\": [" + String.join(", ", rules) + "], \"row_labels\": " + names
                + ", \"col_labels\": " + names + "}"));
        int rows = input.get("rows").asInt();
        int cols = input.get("cols").asInt();
        List<String> cells = new ArrayList<>();
        for (int c = 0; c < cols; c++) {
            cells.add(Integer.toString(n));
        }
        List<String> values = new ArrayList<>();
        for (int r = 0; r < rows; r++) {
            values.add("[" + String.join(", ", cells) + "]");
        }
        TracedGrid world = t.grid("world", Json.parse("{\"values\": [" + String.join(", ", values) + "]}"));
        int[] weights = new int[n];
        List<Json> w = input.get("weights").asList();
        for (int k = 0; k < n; k++) {
            weights[k] = w.get(k).asInt();
        }
        waveFunctionCollapse(world, t, allowed, weights, new Prng(input.get("seed").asLong()));
    }
}

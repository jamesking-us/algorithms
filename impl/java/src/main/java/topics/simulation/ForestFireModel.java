// The forest-fire model of Drossel and Schwabl: trees grow, lightning strikes, and fire spreads from tree to tree.
//
// Every cell is empty, a tree or burning, and all cells change at once, each generation computed from the one
// before: a burning cell burns out and is empty; a tree catches fire if a neighbour above, right, below or left
// of it is burning, and otherwise is struck by lightning with the small chance f; an empty cell grows a tree with
// chance p. Fires sweep through whole clusters of trees, so the forest never settles: it grows dense, burns in
// large fires and grows again.
package topics.simulation;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.Collections;
import java.util.List;

public final class ForestFireModel {
    private ForestFireModel() {}

    static final int EMPTY = 0;
    static final int TREE = 1;
    static final int BURNING = 2;
    private static final int[][] STEPS = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}}; // above, right, below, left

    /** Whether a neighbour of (r, c) above, right, below or left of it is burning. */
    static boolean burningNeighbour(int[][] cells, int r, int c) {
        int rows = cells.length;
        int cols = cells[0].length;
        for (int[] step : STEPS) {
            int nr = r + step[0];
            int nc = c + step[1];
            if (nr >= 0 && nr < rows && nc >= 0 && nc < cols && cells[nr][nc] == BURNING) {
                return true;
            }
        }
        return false;
    }

    /**
     * One generation. {@code cells} is the old forest and is only read; returns the new one. The random draws are
     * made in reading order: one for every tree with no burning neighbour, one for every empty cell.
     */
    static int[][] nextGeneration(TracedGrid forest, int[][] cells, double grow, double lightning, Prng prng) {
        int rows = cells.length;
        int cols = cells[0].length;
        int[][] after = new int[rows][];
        for (int r = 0; r < rows; r++) {
            after[r] = cells[r].clone();
        }
        for (int r = 0; r < rows; r++) {
            for (int c = 0; c < cols; c++) {
                if (cells[r][c] == BURNING) {
                    after[r][c] = EMPTY;
                    forest.mark(r, c, "idle");
                } else if (cells[r][c] == TREE) {
                    if (burningNeighbour(cells, r, c)) {
                        after[r][c] = BURNING;
                        forest.mark(r, c, "path");
                    } else if (prng.nextDouble() < lightning) {
                        after[r][c] = BURNING;
                        forest.mark(r, c, "frontier");
                    }
                } else if (prng.nextDouble() < grow) {
                    after[r][c] = TREE;
                    forest.mark(r, c, "done");
                }
            }
        }
        return after;
    }

    static int count(int[][] cells, int state) {
        int total = 0;
        for (int[] row : cells) {
            for (int cell : row) {
                if (cell == state) {
                    total++;
                }
            }
        }
        return total;
    }

    /** Run for {@code generations} generations, or until nothing burns and nothing can grow or ignite. */
    static int[][] forestFire(TracedGrid forest, TracedPlot chart, Tracer t, int[][] cells, double grow,
                              double lightning, int generations, Prng prng) {
        chart.add("trees", 0, count(cells, TREE));
        chart.add("burning", 0, count(cells, BURNING));
        for (int generation = 1; generation <= generations; generation++) {
            cells = nextGeneration(forest, cells, grow, lightning, prng);
            t.set("generation", generation);
            chart.add("trees", generation, count(cells, TREE));
            chart.add("burning", generation, count(cells, BURNING));
            if (count(cells, BURNING) == 0 && grow == 0 && lightning == 0) {
                t.note("Nothing is burning and nothing can grow: the fire is out.");
                break;
            }
        }
        return cells;
    }

    /** Trees on {@code density} percent of the cells, chosen at random, with fires at the cells listed in {@code fires}. */
    static int[][] startingForest(Json input, Prng prng) {
        int rows = input.get("rows").asInt();
        int cols = input.get("cols").asInt();
        int density = input.get("density").asInt();
        int[][] cells = new int[rows][cols];
        for (int r = 0; r < rows; r++) {
            for (int c = 0; c < cols; c++) {
                cells[r][c] = prng.nextInt(100) < density ? TREE : EMPTY;
            }
        }
        if (input.has("fires")) {
            for (Json fire : input.get("fires").asList()) {
                cells[fire.get(0).asInt()][fire.get(1).asInt()] = BURNING;
            }
        }
        return cells;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Tree");
        t.legend("path", "Burning");
        t.legend("frontier", "Struck by lightning");
        Prng prng = new Prng(input.get("seed").asLong());
        int[][] cells = startingForest(input, prng);
        int rows = cells.length;
        int cols = cells[0].length;
        String row = "\"" + ".".repeat(cols) + "\"";
        TracedGrid forest = t.grid("forest",
                Json.parse("{\"cells\": [" + String.join(", ", Collections.nCopies(rows, row)) + "]}"));
        for (int r = 0; r < forest.rows(); r++) {
            for (int c = 0; c < forest.cols(); c++) {
                if (cells[r][c] == TREE) {
                    forest.mark(r, c, "done");
                } else if (cells[r][c] == BURNING) {
                    forest.mark(r, c, "path");
                }
            }
        }
        TracedPlot chart = t.plot("forest", List.of("trees", "burning"), "generation", "cells");
        double grow = input.get("grow").asDouble();
        double lightning = input.get("lightning").asDouble();
        t.set("p (grow)", grow);
        t.set("f (lightning)", lightning);
        forestFire(forest, chart, t, cells, grow, lightning, input.get("generations").asInt(), prng);
    }
}

// Conway's Game of Life: every cell lives or dies by counting its eight neighbours, all at once.
//
// A live cell with two or three live neighbours survives; a dead cell with exactly three comes
// alive; every other cell is dead in the next generation. Each generation is computed from a copy
// of the one before, so no cell sees a neighbour that has already changed.
package topics.simulation;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.Arrays;
import java.util.List;

public final class GameOfLife {
    private GameOfLife() {}

    private static final int[][] OFFSETS = {{-1, -1}, {-1, 0}, {-1, 1}, {0, -1}, {0, 1}, {1, -1}, {1, 0}, {1, 1}};

    /** How many of the eight cells around (r, c) are alive. With {@code wrap} the board is a torus. */
    private static int liveNeighbours(boolean[][] alive, int r, int c, boolean wrap) {
        int rows = alive.length;
        int cols = alive[0].length;
        int count = 0;
        for (int[] offset : OFFSETS) {
            int nr = r + offset[0];
            int nc = c + offset[1];
            if (wrap) {
                nr = (nr + rows) % rows;
                nc = (nc + cols) % cols;
            } else if (nr < 0 || nr >= rows || nc < 0 || nc >= cols) {
                continue; // off the edge of a bounded board: always dead
            }
            if (alive[nr][nc]) {
                count++;
            }
        }
        return count;
    }

    /** One generation. Returns the new board; {@code alive} is the old one and is only read. */
    public static boolean[][] step(TracedGrid board, boolean[][] alive, boolean wrap) {
        int rows = alive.length;
        int cols = alive[0].length;
        boolean[][] after = new boolean[rows][cols];
        for (int r = 0; r < rows; r++) {
            for (int c = 0; c < cols; c++) {
                int n = liveNeighbours(alive, r, c, wrap);
                after[r][c] = n == 3 || (alive[r][c] && n == 2);
                if (after[r][c] && !alive[r][c]) {
                    board.mark(r, c, "frontier"); // will be born
                } else if (alive[r][c] && !after[r][c]) {
                    board.mark(r, c, "rejected"); // will die
                }
            }
        }
        // Only now, with every decision taken, does the board change.
        for (int r = 0; r < rows; r++) {
            for (int c = 0; c < cols; c++) {
                if (after[r][c] && !alive[r][c]) {
                    board.mark(r, c, "done");
                } else if (alive[r][c] && !after[r][c]) {
                    board.mark(r, c, "idle");
                }
            }
        }
        return after;
    }

    private static int population(boolean[][] alive) {
        int count = 0;
        for (boolean[] row : alive) {
            for (boolean live : row) {
                if (live) {
                    count++;
                }
            }
        }
        return count;
    }

    /** Run until {@code generations} have passed or the board stops changing. Returns the generation reached. */
    public static int gameOfLife(TracedGrid board, TracedPlot chart, Tracer t, boolean[][] alive, boolean wrap, int generations) {
        for (int r = 0; r < board.rows(); r++) {
            for (int c = 0; c < board.cols(); c++) {
                if (alive[r][c]) {
                    board.mark(r, c, "done");
                }
            }
        }
        int generation = 0;
        t.set("generation", generation);
        t.set("population", population(alive));
        chart.add("population", generation, population(alive));
        while (generation < generations) {
            boolean[][] after = step(board, alive, wrap);
            generation++;
            t.set("generation", generation);
            t.set("population", population(after));
            chart.add("population", generation, population(after));
            if (Arrays.deepEquals(after, alive)) {
                t.note("Nothing changed: the board has settled into a still life.");
                return generation;
            }
            alive = after;
        }
        return generation;
    }

    /** The cells drawn as O in the input, or, given a seed, a random soup in which each cell is alive with the given chance. */
    private static boolean[][] startingBoard(Json input, int rows, int cols) {
        boolean[][] alive = new boolean[rows][cols];
        if (input.has("seed")) {
            Prng prng = new Prng(input.get("seed").asLong());
            int percent = input.get("percent").asInt();
            for (int r = 0; r < rows; r++) {
                for (int c = 0; c < cols; c++) {
                    alive[r][c] = prng.nextInt(100) < percent;
                }
            }
            return alive;
        }
        List<Json> cells = input.get("board").get("cells").asList();
        for (int r = 0; r < rows; r++) {
            String line = cells.get(r).asString();
            for (int c = 0; c < cols; c++) {
                alive[r][c] = line.charAt(c) == 'O';
            }
        }
        return alive;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Alive");
        t.legend("frontier", "Being born");
        t.legend("rejected", "Dying");
        TracedGrid board = t.grid("board", input.get("board"));
        TracedPlot chart = t.plot("population", List.of("population"), "generation", "cells alive");
        boolean[][] alive = startingBoard(input, board.rows(), board.cols());
        gameOfLife(board, chart, t, alive, input.get("wrap").asBoolean(), input.get("generations").asInt());
    }
}

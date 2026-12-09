// Langton's ant: on a white cell turn right, on a black cell turn left; flip the cell and step forward.
//
// Two rules and a board of white cells give a hundred steps of tidy patterns, ten thousand steps
// of apparent chaos, and then a "highway" that the ant builds for ever, repeating every 104 steps.
package topics.simulation;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.List;

public final class LangtonsAnt {
    private LangtonsAnt() {}

    private static final List<String> HEADINGS = List.of("up", "right", "down", "left");
    private static final int[] DR = {-1, 0, 1, 0}; // a step in each heading, in the same order
    private static final int[] DC = {0, 1, 0, -1};

    private static String colour(boolean black) {
        return black ? "done" : "idle";
    }

    /** After steps that were not shown, redraw the cells that changed and the ant. Returns where the ant is drawn. */
    private static int catchUp(TracedGrid board, Tracer t, boolean[] black, boolean[] shown, int shownAnt, int ant,
            int heading, int step) {
        for (int cell = 0; cell < board.size(); cell++) {
            if (cell != ant && (black[cell] != shown[cell] || cell == shownAnt)) {
                board.markCell(cell, colour(black[cell]));
                shown[cell] = black[cell];
            }
        }
        if (ant >= 0) {
            board.markCell(ant, "active");
            t.set("heading", HEADINGS.get(heading));
        }
        t.set("step", step);
        return ant;
    }

    /**
     * Move the ant {@code steps} times, or until it walks off the board. Returns the number of steps taken.
     * The first {@code detailedSteps} steps are shown one by one; after that the board is shown every
     * {@code showEvery} steps.
     */
    public static int langtonsAnt(TracedGrid board, Tracer t, boolean[] black, int r, int c, int heading, int steps,
            int detailedSteps, int showEvery) {
        int rows = board.rows();
        int cols = board.cols();
        board.mark(r, c, "active");
        t.set("heading", HEADINGS.get(heading));
        boolean[] shown = black.clone(); // what is on screen, which lags behind while recording is paused
        int shownAnt = -1;
        boolean paused = false;
        int step = 0;
        while (step < steps) {
            if (step == detailedSteps) {
                t.note("Skipping ahead: from here on the board is shown every " + showEvery + " steps.");
                t.pause();
                paused = true;
                shown = black.clone();
                shownAnt = board.cell(r, c);
            }
            int cell = board.cell(r, c);
            if (black[cell]) {
                heading = (heading + 3) % 4; // on black, turn left
            } else {
                heading = (heading + 1) % 4; // on white, turn right
            }
            black[cell] = !black[cell]; // flip the cell
            board.mark(r, c, colour(black[cell]));
            r += DR[heading]; // and step forward
            c += DC[heading];
            step++;
            if (r < 0 || r >= rows || c < 0 || c >= cols) {
                break;
            }
            board.mark(r, c, "active");
            t.set("heading", HEADINGS.get(heading));
            t.set("step", step);
            if (paused && step % showEvery == 0 && step < steps) {
                t.resume();
                shownAnt = catchUp(board, t, black, shown, shownAnt, board.cell(r, c), heading, step);
                t.pause();
            }
        }
        boolean onBoard = r >= 0 && r < rows && c >= 0 && c < cols;
        if (paused) {
            t.resume();
            catchUp(board, t, black, shown, shownAnt, onBoard ? board.cell(r, c) : -1, heading, step);
        } else if (!onBoard) {
            t.set("step", step);
        }
        if (!onBoard) {
            t.note("The ant has walked off the board after " + step + " steps.");
        }
        return step;
    }

    public static void run(Json input, Tracer t) {
        TracedGrid board = t.grid("board", input.get("board"));
        boolean[] black = new boolean[board.size()];
        List<Json> lines = input.get("board").get("cells").asList();
        for (int r = 0; r < lines.size(); r++) {
            String line = lines.get(r).asString();
            for (int c = 0; c < line.length(); c++) {
                black[r * line.length() + c] = line.charAt(c) == 'B';
            }
        }
        for (int cell = 0; cell < board.size(); cell++) {
            if (black[cell]) {
                board.markCell(cell, "done");
            }
        }
        Json ant = input.get("ant");
        langtonsAnt(board, t, black, ant.get(0).asInt(), ant.get(1).asInt(), HEADINGS.indexOf(input.get("heading").asString()),
                input.get("steps").asInt(), input.get("detailed_steps").asInt(), input.get("show_every").asInt());
    }
}

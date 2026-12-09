// Word search: find a word in a grid of letters along a path of neighbouring cells, using no cell twice.
//
// Depth-first search with backtracking: mark a cell while it is on the path, unmark it on the way back.
package topics.recursion;

import algoviz.Json;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class WordSearch {
    // Up, right, down, left: the order every grid in this project uses.
    private static final int[][] STEPS = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};

    private final List<TracedText> rows; // rows.get(r) is row r of the grid, one letter per cell
    private final TracedText word;
    private final Tracer t;
    private final boolean[][] onPath;
    private final List<int[]> path = new ArrayList<>();

    public WordSearch(List<TracedText> rows, TracedText word, Tracer t) {
        this.rows = rows;
        this.word = word;
        this.t = t;
        this.onPath = new boolean[rows.size()][rows.get(0).size()];
    }

    /** Try every cell as the start. Return the cells of the first path that spells the word, or an empty list. */
    public List<int[]> find() {
        for (int r = 0; r < rows.size(); r++) {
            for (int c = 0; c < rows.get(r).size(); c++) {
                if (search(r, c, 0)) {
                    return path;
                }
            }
        }
        return new ArrayList<>();
    }

    /** Can the path go on from cell (r, c) and spell the word from letter i on? */
    private boolean search(int r, int c, int i) {
        if (!rows.get(r).equal(c, word, i)) {
            return false;
        }
        t.enter("search", "row", r, "col", c, "i", i);
        onPath[r][c] = true; // mark: this cell is in use
        path.add(new int[] {r, c});
        rows.get(r).mark(c, "path");
        word.mark(i, "path");
        if (i + 1 == word.size()) {
            t.exit();
            return true;
        }
        for (int[] step : STEPS) {
            int nr = r + step[0];
            int nc = c + step[1];
            if (nr >= 0 && nr < rows.size() && nc >= 0 && nc < rows.get(nr).size() && !onPath[nr][nc]) {
                if (search(nr, nc, i + 1)) {
                    t.exit();
                    return true;
                }
            }
        }
        onPath[r][c] = false; // unmark: a different path may use this cell
        path.remove(path.size() - 1);
        rows.get(r).mark(c, "idle");
        word.mark(i, "idle");
        t.exit();
        return false;
    }

    public static void run(Json input, Tracer t) {
        t.legend("path", "On the path");
        Json grid = input.get("grid");
        List<TracedText> rows = new ArrayList<>();
        for (int r = 0; r < grid.size(); r++) {
            rows.add(t.text("row " + r, grid.get(r).asString()));
        }
        for (int r = 1; r < rows.size(); r++) {
            rows.get(r).align(rows.get(0), 0); // draw the rows one under another, as a grid
        }
        String text = input.get("word").asString();
        TracedText word = t.text("word", text);
        if (new WordSearch(rows, word, t).find().isEmpty()) {
            t.note("No path of neighbouring cells spells " + text);
        }
    }
}

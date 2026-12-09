// Knight's tour: visit every square once with a knight, always moving to the square with the fewest onward moves.
//
// That rule, Warnsdorff's, almost never meets a dead end. When it does, the search backs up and tries
// the next square in the same order.
package topics.recursion;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;

/** Searches for a tour of an n-by-n board, numbering the squares in the order the knight visits them. */
public final class KnightsTour {
    /** The eight knight moves, clockwise from two up and one right. Ties between squares are broken in this order. */
    private static final int[][] MOVES = {{-2, 1}, {-1, 2}, {1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}};

    /** A square the knight could jump to, with the number of onward moves it has. */
    private record Candidate(int degree, int r, int c) {}

    private final TracedGrid board;
    private final Tracer t;
    private final int n;
    private final boolean[][] visited;
    private int backtracks;

    private KnightsTour(TracedGrid board, Tracer t) {
        this.board = board;
        this.t = t;
        this.n = board.rows();
        this.visited = new boolean[n][n];
    }

    /** Is (r, c) on the board and not visited yet? */
    private boolean free(int r, int c) {
        return r >= 0 && r < n && c >= 0 && c < n && !visited[r][c];
    }

    /** How many free squares a knight standing on (r, c) could jump to. */
    private int onward(int r, int c) {
        int count = 0;
        for (int[] move : MOVES) {
            if (free(r + move[0], c + move[1])) {
                count++;
            }
        }
        return count;
    }

    /** The knight makes its move-th jump to (r, c). Complete the tour from there, or return false. */
    private boolean visit(int r, int c, int move) {
        visited[r][c] = true;
        board.set(r, c, move);
        if (move == n * n) {
            board.mark(r, c, "path"); // the last square: every square has its number
            return true;
        }
        board.mark(r, c, "active");

        // Warnsdorff's rule: look at every free square in reach and count its onward moves.
        List<Candidate> candidates = new ArrayList<>(); // in the order of MOVES
        for (int[] step : MOVES) {
            int nr = r + step[0];
            int nc = c + step[1];
            if (free(nr, nc)) {
                int degree = onward(nr, nc);
                board.set(nr, nc, degree); // shown on the empty square until the choice is made
                candidates.add(new Candidate(degree, nr, nc));
            }
        }
        // Fewest onward moves first; the sort is stable, so ties keep the order of MOVES.
        candidates.sort(Comparator.comparingInt(Candidate::degree));
        for (Candidate next : candidates) {
            board.clear(next.r(), next.c());
        }
        if (candidates.isEmpty()) {
            board.mark(r, c, "rejected"); // a dead end before the board is full
        }

        for (Candidate next : candidates) {
            board.mark(r, c, "visited");
            if (visit(next.r(), next.c(), move + 1)) {
                return true;
            }
            backtracks++; // back here: try the next square in the same order
            t.set("backtracks", backtracks);
            board.mark(r, c, "active");
        }

        // Every square in reach led to a dead end: take this jump back.
        visited[r][c] = false;
        board.clear(r, c);
        board.mark(r, c, "idle");
        return false;
    }

    /** Look for a tour of the board starting at (row, col). The board's cells end up holding the move numbers. */
    public static boolean find(TracedGrid board, Tracer t, int row, int col) {
        KnightsTour tour = new KnightsTour(board, t);
        boolean found = tour.visit(row, col, 1);
        if (found) {
            board.mark(row, col, "path");
        } else {
            t.note("Every order has been tried: there is no tour from this square");
        }
        return found;
    }

    public static void run(Json input, Tracer t) {
        int n = input.get("n").asInt();
        List<String> rows = new ArrayList<>();
        List<String> cols = new ArrayList<>();
        for (int k = 0; k < n; k++) {
            rows.add(String.valueOf(n - k));
            cols.add(String.valueOf((char) ('a' + k)));
        }
        TracedGrid board = t.table("board", rows, cols);
        t.legend("active", "Knight");
        t.legend("visited", "Visited");
        t.legend("rejected", "Dead end");
        t.legend("path", "First and last square");
        Json start = input.get("start");
        find(board, t, start.get(0).asInt(), start.get(1).asInt());
    }
}

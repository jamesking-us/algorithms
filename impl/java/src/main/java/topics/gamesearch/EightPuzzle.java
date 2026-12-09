// The eight puzzle by A*: slide tiles into order, always expanding the board that looks cheapest to finish from.
package topics.gamesearch;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPriorityQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.HashMap;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;

public final class EightPuzzle {
    private static final int[] GOAL = {1, 2, 3, 4, 5, 6, 7, 8, 0}; // 0 is the blank
    private static final int[] ROW_STEP = {-1, 0, 1, 0}; // the blank moves up, right, down, left
    private static final int[] COL_STEP = {0, 1, 0, -1};

    private final TracedGrid board;
    private final String heuristic;
    private final Tracer t;
    private final int[] shown = new int[9]; // the tiles the board on screen holds

    EightPuzzle(TracedGrid board, String heuristic, Tracer t) {
        this.board = board;
        this.heuristic = heuristic;
        this.t = t;
        for (int i = 0; i < 9; i++) {
            shown[i] = board.value(i / 3, i % 3);
        }
    }

    /** A board as one number, its tiles read row by row: 123456780 is the goal. */
    static int encode(int[] tiles) {
        int code = 0;
        for (int tile : tiles) {
            code = code * 10 + tile;
        }
        return code;
    }

    static int[] decode(int code) {
        int[] tiles = new int[9];
        for (int i = 8; i >= 0; i--) {
            tiles[i] = code % 10;
            code /= 10;
        }
        return tiles;
    }

    private static int blankOf(int[] tiles) {
        for (int i = 0; i < 9; i++) {
            if (tiles[i] == 0) {
                return i;
            }
        }
        return -1;
    }

    /** A slide never changes whether the number of tile pairs out of order is even, and the goal has none. */
    static boolean solvable(int[] tiles) {
        int inversions = 0;
        for (int i = 0; i < 9; i++) {
            for (int j = i + 1; j < 9; j++) {
                if (tiles[i] != 0 && tiles[j] != 0 && tiles[i] > tiles[j]) {
                    inversions++;
                }
            }
        }
        return inversions % 2 == 0;
    }

    /** How far every tile is from its place, in moves, ignoring that tiles block each other. */
    static int manhattan(int[] tiles) {
        int total = 0;
        for (int i = 0; i < 9; i++) {
            if (tiles[i] != 0) {
                int home = tiles[i] - 1;
                total += Math.abs(i / 3 - home / 3) + Math.abs(i % 3 - home % 3);
            }
        }
        return total;
    }

    /** How many tiles are not in their place: each needs at least one move. */
    static int misplaced(int[] tiles) {
        int count = 0;
        for (int i = 0; i < 9; i++) {
            if (tiles[i] != 0 && tiles[i] != GOAL[i]) {
                count++;
            }
        }
        return count;
    }

    private int estimate(int[] tiles) {
        return heuristic.equals("manhattan") ? manhattan(tiles) : misplaced(tiles);
    }

    /** Put a board on screen, changing only the cells that differ. */
    private void show(int[] tiles) {
        for (int i = 0; i < 9; i++) {
            if (tiles[i] != shown[i]) {
                if (tiles[i] == 0) {
                    board.clear(i / 3, i % 3);
                } else {
                    board.set(i / 3, i % 3, tiles[i]);
                }
                shown[i] = tiles[i];
            }
        }
    }

    /**
     * A*: expand boards in order of moves made so far plus estimated moves still to make.
     *
     * <p>Both heuristics never overestimate, so the first time the goal is expanded its path is
     * as short as possible. Returns the boards from start to goal, as numbers.
     */
    List<Integer> search(int[] start) {
        TracedPriorityQueue open = t.priorityQueue("open");
        Map<Integer, Integer> moves = new HashMap<>(); // the fewest moves known to reach each board
        Map<Integer, Integer> parent = new HashMap<>();
        Set<Integer> closed = new HashSet<>();
        moves.put(encode(start), 0);
        parent.put(encode(start), -1);
        open.push(encode(start), estimate(start));
        int expanded = 0;
        int goal = encode(GOAL);
        while (!open.isEmpty()) {
            int code = open.pop();
            if (!closed.add(code)) {
                continue; // an older entry for a board already expanded by a shorter way
            }
            int[] tiles = decode(code);
            show(tiles);
            expanded++;
            t.set("moves made", moves.get(code));
            t.set("estimate left", estimate(tiles));
            t.set("expanded", expanded);
            if (code == goal) {
                break;
            }
            int blank = blankOf(tiles);
            for (int k = 0; k < 4; k++) {
                int r = blank / 3 + ROW_STEP[k];
                int c = blank % 3 + COL_STEP[k];
                if (r < 0 || r > 2 || c < 0 || c > 2) {
                    continue;
                }
                int[] child = tiles.clone();
                child[blank] = child[r * 3 + c];
                child[r * 3 + c] = 0;
                int childCode = encode(child);
                if (closed.contains(childCode)) {
                    continue;
                }
                Integer known = moves.get(childCode);
                if (known == null || moves.get(code) + 1 < known) {
                    moves.put(childCode, moves.get(code) + 1);
                    parent.put(childCode, code);
                    open.push(childCode, moves.get(childCode) + estimate(child));
                }
            }
        }
        List<Integer> path = new ArrayList<>(List.of(goal));
        while (parent.get(path.get(path.size() - 1)) != -1) {
            path.add(parent.get(path.get(path.size() - 1)));
        }
        Collections.reverse(path);
        t.note("Solved in " + (path.size() - 1) + " moves after expanding " + expanded
                + " boards. Now the moves from the start");
        return path;
    }

    /** Show the solution one slide at a time, marking each tile that moves. */
    void replay(List<Integer> path) {
        show(decode(path.get(0)));
        t.set("estimate left", null);
        t.set("expanded", null);
        int landed = -1;
        for (int k = 1; k < path.size(); k++) {
            if (landed != -1) {
                board.mark(landed / 3, landed % 3, "idle");
            }
            landed = blankOf(decode(path.get(k - 1))); // the tile slides into where the blank was
            t.set("moves made", k);
            show(decode(path.get(k)));
            board.mark(landed / 3, landed % 3, "path");
        }
    }

    /**
     * Count, on screen, the pairs of tiles out of order when the board is read row by row,
     * marking the tiles that are part of such a pair. Returns the count.
     */
    static int showDisorder(TracedGrid board, int[] tiles, Tracer t) {
        int pairs = 0;
        t.set("pairs out of order", pairs);
        boolean[] involved = new boolean[9];
        for (int i = 0; i < 9; i++) {
            if (tiles[i] == 0) {
                continue;
            }
            board.mark(i / 3, i % 3, "active");
            for (int j = i + 1; j < 9; j++) {
                if (tiles[j] != 0 && tiles[i] > tiles[j]) {
                    pairs++;
                    t.set("pairs out of order", pairs);
                    involved[i] = true;
                    involved[j] = true;
                    board.mark(j / 3, j % 3, "rejected");
                }
            }
            board.mark(i / 3, i % 3, involved[i] ? "rejected" : "visited");
        }
        return pairs;
    }

    public static void run(Json input, Tracer t) {
        int[] tiles = new int[9];
        List<String> rows = new ArrayList<>();
        int i = 0;
        for (Json row : input.get("board").asList()) {
            List<String> cells = new ArrayList<>();
            for (Json tile : row.asList()) {
                tiles[i] = tile.asInt();
                cells.add(tiles[i] != 0 ? String.valueOf(tiles[i]) : "null");
                i++;
            }
            rows.add("[" + String.join(", ", cells) + "]");
        }
        TracedGrid board = t.grid("board", Json.parse("{\"values\": [" + String.join(", ", rows) + "]}"));
        if (!solvable(tiles)) {
            int pairs = showDisorder(board, tiles, t);
            String counted = pairs == 1 ? "1 pair of tiles is" : pairs + " pairs of tiles are";
            t.note(counted + " out of order, an odd number. Every slide keeps that number odd or even, and the goal has none: "
                    + "no solution");
            return;
        }
        EightPuzzle puzzle = new EightPuzzle(board, input.get("heuristic").asString(), t);
        List<Integer> path = puzzle.search(tiles);
        puzzle.replay(path);
    }
}

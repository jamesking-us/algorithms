// Elementary cellular automata: a row of cells, each next state looked up from its three-cell neighbourhood.
//
// A neighbourhood of three cells, each 0 or 1, is one of eight patterns, 111 down to 000. The rule
// number, written in binary, lists the new state for each pattern: bit k is the new state for the
// pattern whose value is k. Every generation is one row, and the rows fill the grid downwards.
package topics.simulation;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ElementaryCellularAutomaton {
    private ElementaryCellularAutomaton() {}

    private static final List<String> PATTERNS = List.of("111", "110", "101", "100", "011", "010", "001", "000");

    /** The rule written out as a table: under each pattern, the state it produces. */
    public static TracedGrid ruleTable(Tracer t, int rule) {
        TracedGrid table = t.table("rule", List.of("rule " + rule), PATTERNS);
        for (int k = 0; k < 8; k++) {
            table.set(0, k, (rule >> (7 - k)) & 1);
        }
        return table;
    }

    /** A live cell holds 1 and is coloured; a dead cell is left empty. */
    private static void showLive(TracedGrid world, int r, int c) {
        world.set(r, c, 1);
        world.mark(r, c, "done");
    }

    /** The state of cell c of the previous row, which is row r - 1 of the grid. Off the ends: 0, or wrap around. */
    private static int cellAbove(TracedGrid world, int[] row, int r, int c, boolean wrap) {
        int cols = row.length;
        if (wrap) {
            c = (c + cols) % cols;
        } else if (c < 0 || c >= cols) {
            return 0;
        }
        world.get(r - 1, c);
        return row[c];
    }

    /** Compute row r of the grid from row r - 1, which is {@code row}. */
    private static int[] nextRow(TracedGrid world, TracedGrid table, int[] row, int r, boolean wrap) {
        int[] next = new int[row.length];
        for (int c = 0; c < row.length; c++) {
            int left = cellAbove(world, row, r, c - 1, wrap);
            int centre = cellAbove(world, row, r, c, wrap);
            int right = cellAbove(world, row, r, c + 1, wrap);
            int pattern = 4 * left + 2 * centre + right;
            next[c] = table.get(0, 7 - pattern);
            if (next[c] == 1) {
                showLive(world, r, c);
            }
        }
        return next;
    }

    /** Fill the grid row by row. Rows after the first {@code detailedRows} are computed without showing each lookup. */
    public static List<int[]> automaton(TracedGrid world, TracedGrid table, Tracer t, int[] first, boolean wrap, int detailedRows) {
        List<int[]> rows = new ArrayList<>();
        rows.add(first);
        for (int c = 0; c < first.length; c++) {
            if (first[c] == 1) {
                showLive(world, 0, c);
            }
        }
        for (int r = 1; r < world.rows(); r++) {
            boolean detailed = r <= detailedRows;
            if (r == detailedRows + 1) {
                t.note("Skipping ahead: each further row is worked out the same way, and only its result is shown.");
            }
            if (!detailed) {
                t.pause();
            }
            rows.add(nextRow(world, table, rows.get(rows.size() - 1), r, wrap));
            if (!detailed) {
                t.resume();
                for (int c = 0; c < first.length; c++) {
                    if (rows.get(r)[c] == 1) {
                        showLive(world, r, c);
                    }
                }
            }
            t.set("generation", r);
        }
        return rows;
    }

    /** The live cells drawn as O in the input's first row or, given a seed, each cell live with the given chance. */
    private static int[] firstRow(Json input, int cols) {
        int[] first = new int[cols];
        if (input.has("seed")) {
            Prng prng = new Prng(input.get("seed").asLong());
            int percent = input.get("percent").asInt();
            for (int c = 0; c < cols; c++) {
                first[c] = prng.nextInt(100) < percent ? 1 : 0;
            }
            return first;
        }
        String line = input.get("world").get("cells").get(0).asString();
        for (int c = 0; c < cols; c++) {
            first[c] = line.charAt(c) == 'O' ? 1 : 0;
        }
        return first;
    }

    public static void run(Json input, Tracer t) {
        TracedGrid world = t.grid("world", input.get("world"));
        TracedGrid table = ruleTable(t, input.get("rule").asInt());
        automaton(world, table, t, firstRow(input, world.cols()), input.get("wrap").asBoolean(),
                input.get("detailed_rows").asInt());
    }
}

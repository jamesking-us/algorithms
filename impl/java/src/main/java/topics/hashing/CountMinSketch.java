// A Count-Min sketch: a small table of counters that says how often each item of a stream
// has occurred, never too low and seldom much too high, without storing the items.
package topics.hashing;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

/** Counts of the items of a stream, in rows of counters. At most four rows. */
public final class CountMinSketch {
    private static final long PRIME = 2147483647L; // 2^31 - 1

    // Row r hashes with ((A[r] * code + B[r]) mod PRIME) mod columns: a different function for each row.
    private static final long[] A = {742938285L, 950706376L, 1226874159L, 62089911L};
    private static final long[] B = {11, 23, 37, 59};

    private final Tracer t;
    private final int rows;
    private final int columns;
    private final TracedGrid counters;
    private int[] touched = new int[0]; // the columns marked for the last item, one in each row

    public CountMinSketch(Tracer t, int rows, int columns) {
        this.t = t;
        this.rows = rows;
        this.columns = columns;
        List<String> rowNames = new ArrayList<>();
        for (int row = 0; row < rows; row++) {
            rowNames.add("h" + (row + 1));
        }
        List<String> columnNames = new ArrayList<>();
        for (int column = 0; column < columns; column++) {
            columnNames.add(String.valueOf(column));
        }
        this.counters = t.table("counters", rowNames, columnNames); // an empty cell is a counter at zero
    }

    /** A number computed from every letter of the word, in order. */
    public static long codeOf(String word) {
        long h = 0;
        for (int i = 0; i < word.length(); i++) {
            h = (h * 31 + word.charAt(i)) & 0x7FFFFFFF; // keep 31 bits: the same in every language
        }
        return h;
    }

    /** The hash function of a row: which of the row's counters belongs to the word. */
    public int column(int row, String word) {
        return (int) (((A[row] * codeOf(word) + B[row]) % PRIME) % columns);
    }

    /** Hash the word once for each row and mark its counter in every row. */
    private int[] locate(String word) {
        for (int row = 0; row < touched.length; row++) {
            counters.mark(row, touched[row], "idle");
        }
        touched = new int[rows];
        StringBuilder listed = new StringBuilder();
        for (int row = 0; row < rows; row++) {
            touched[row] = column(row, word);
            listed.append(row > 0 ? ", " : "").append(touched[row]);
        }
        t.set("hash", word + ": columns " + listed);
        for (int row = 0; row < rows; row++) {
            counters.mark(row, touched[row], "active");
        }
        return touched;
    }

    /** Count one more occurrence of the word: add one to its counter in every row. */
    public void add(String word) {
        int[] columns = locate(word);
        for (int row = 0; row < rows; row++) {
            counters.set(row, columns[row], counters.value(row, columns[row]) + 1);
        }
    }

    /** How often the word was added: the smallest of its counters. Never less than the truth. */
    public int estimate(String word) {
        int[] columns = locate(word);
        int smallest = counters.get(0, columns[0]);
        StringBuilder seen = new StringBuilder(String.valueOf(smallest));
        for (int row = 1; row < rows; row++) {
            int count = counters.get(row, columns[row]);
            seen.append(", ").append(count);
            if (count < smallest) {
                smallest = count;
            }
        }
        t.set("estimate", "min(" + seen + ") = " + smallest);
        return smallest;
    }

    public static void run(Json input, Tracer t) {
        CountMinSketch sketch = new CountMinSketch(t, input.get("rows").asInt(), input.get("columns").asInt());
        Map<String, Integer> truth = new HashMap<>(); // the exact counts, which the sketch exists to avoid storing
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            String word = operation.get(1).asString();
            if (name.equals("add")) {
                sketch.add(word);
                truth.merge(word, 1, Integer::sum);
            } else if (name.equals("estimate")) {
                int estimate = sketch.estimate(word);
                int count = truth.getOrDefault(word, 0);
                if (estimate == count) {
                    t.note(word + ": the estimate is " + estimate + " and the true count is " + count + ": exact");
                } else {
                    t.note(word + ": the estimate is " + estimate + " and the true count is " + count + ": "
                            + (estimate - count) + " too high");
                }
            }
        }
    }
}

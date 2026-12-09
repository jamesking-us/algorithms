// Bitset: a set of small integers kept as the bits of a few machine words. Adding, removing and
// testing touch one bit; union, intersection and difference combine a whole word at a time.
package topics.linear;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Three sets of the integers 0 to universe-1: A, B and C, the result of combining A and B.
 *
 * <p>Each set is {@code words} rows of the table, one per word. Element x lives in word x / WORD, at bit
 * x % WORD; the row shows the word's bits, the highest on the left, and then the word as a number.
 */
public final class Bitset {
    public static final int WORD = 8; // bits per word: 64 on a real machine, 8 here so that every bit fits on screen
    private static final int VALUE = WORD; // the table's last column holds each word as a number
    private static final List<String> NAMES = List.of("A", "B", "C");

    private final Tracer t;
    private final int words;
    private final TracedGrid table;
    private final List<int[]> marked = new ArrayList<>(); // {row, column} of each cell marked since the last clear

    public Bitset(Tracer t, int universe, int[] a, int[] b) {
        this.t = t;
        this.words = (universe + WORD - 1) / WORD;
        // The starting words, worked out before the table is drawn.
        int[] start = new int[3 * words];
        for (int x : a) {
            start[rowOf(0, x / WORD)] |= 1 << (x % WORD);
        }
        for (int x : b) {
            start[rowOf(1, x / WORD)] |= 1 << (x % WORD);
        }
        List<String> values = new ArrayList<>();
        for (int word : start) {
            List<String> cells = new ArrayList<>();
            for (int bit = WORD - 1; bit >= 0; bit--) {
                cells.add(((word >> bit) & 1) == 1 ? "1" : "null");
            }
            cells.add(String.valueOf(word));
            values.add("[" + String.join(", ", cells) + "]");
        }
        List<String> rows = new ArrayList<>();
        for (String name : NAMES) {
            for (int w = 0; w < words; w++) {
                rows.add("\"" + name + " word " + w + "\"");
            }
        }
        List<String> columns = new ArrayList<>();
        for (int bit = WORD - 1; bit >= 0; bit--) {
            columns.add("\"" + bit + "\"");
        }
        columns.add("\"value\"");
        this.table = t.grid("bits", Json.parse("{\"values\": [" + String.join(", ", values) + "], \"row_labels\": ["
                + String.join(", ", rows) + "], \"col_labels\": [" + String.join(", ", columns) + "]}"));
    }

    public int words() {
        return words;
    }

    private int rowOf(int s, int w) {
        return s * words + w;
    }

    private static int column(int bit) {
        return WORD - 1 - bit;
    }

    /** Write a word back, and show each bit that changed. */
    private void store(int row, int word) {
        int old = table.value(row, VALUE);
        table.set(row, VALUE, word);
        for (int bit = 0; bit < WORD; bit++) {
            int mask = 1 << bit;
            if ((old & mask) != (word & mask)) {
                if ((word & mask) != 0) {
                    table.set(row, column(bit), 1);
                } else {
                    table.clear(row, column(bit));
                }
            }
        }
    }

    private void mark(int row, int bit, String state) {
        table.mark(row, column(bit), state);
        marked.add(new int[] {row, column(bit)});
    }

    public void clearMarks() {
        for (int[] cell : marked) {
            table.mark(cell[0], cell[1], "idle");
        }
        marked.clear();
    }

    /** Set bit x % WORD of word x / WORD. */
    public void add(int s, int x) {
        int row = rowOf(s, x / WORD);
        int word = table.get(row, VALUE);
        store(row, word | (1 << (x % WORD)));
        mark(row, x % WORD, "active");
    }

    /** Clear bit x % WORD of word x / WORD: AND with a mask that has every other bit set. */
    public void remove(int s, int x) {
        int row = rowOf(s, x / WORD);
        int word = table.get(row, VALUE);
        store(row, word & ~(1 << (x % WORD)));
        mark(row, x % WORD, "active");
    }

    /** Test bit x % WORD of word x / WORD. */
    public boolean contains(int s, int x) {
        int row = rowOf(s, x / WORD);
        int word = table.get(row, VALUE);
        boolean found = ((word >> (x % WORD)) & 1) == 1;
        mark(row, x % WORD, found ? "path" : "rejected");
        return found;
    }

    /** C = A | B, A &amp; B or A &amp; ~B, one word at a time: a single instruction covers WORD elements. */
    public void combine(String operation) {
        for (int w = 0; w < words; w++) {
            int a = table.get(rowOf(0, w), VALUE);
            int b = table.get(rowOf(1, w), VALUE);
            int word = switch (operation) {
                case "union" -> a | b;
                case "intersection" -> a & b;
                default -> a & ~b;
            };
            store(rowOf(2, w), word);
        }
    }

    /** The number of elements: in each word, clear the lowest set bit until none is left. */
    public int count(int s) {
        int total = 0;
        for (int w = 0; w < words; w++) {
            int row = rowOf(s, w);
            int word = table.get(row, VALUE);
            while (word != 0) {
                int bit = Integer.numberOfTrailingZeros(word); // the number of zeros below the lowest set bit
                mark(row, bit, "done");
                word &= word - 1; // subtracting 1 turns the lowest set bit off and the zeros below it on
                total++;
                t.set("count", total);
            }
        }
        return total;
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Changed");
        t.legend("path", "Present");
        t.legend("rejected", "Absent");
        t.legend("done", "Counted");
        Bitset sets = new Bitset(t, input.get("universe").asInt(), input.get("a").asIntArray(), input.get("b").asIntArray());
        for (Json operation : input.get("operations").asList()) {
            sets.clearMarks();
            String name = operation.get(0).asString();
            if (name.equals("union") || name.equals("intersection") || name.equals("difference")) {
                String symbol = switch (name) {
                    case "union" -> "A | B";
                    case "intersection" -> "A & B";
                    default -> "A & ~B";
                };
                t.note("C = " + symbol + ": " + sets.words() + " word operations");
                sets.combine(name);
                continue;
            }
            String setName = operation.get(1).asString();
            int s = NAMES.indexOf(setName);
            if (name.equals("add")) {
                sets.add(s, operation.get(2).asInt());
            } else if (name.equals("remove")) {
                sets.remove(s, operation.get(2).asInt());
            } else if (name.equals("contains")) {
                int x = operation.get(2).asInt();
                boolean found = sets.contains(s, x);
                t.note(x + " is " + (found ? "" : "not ") + "in " + setName);
            } else {
                int total = sets.count(s);
                t.note(setName + " has " + total + " elements");
            }
        }
    }
}

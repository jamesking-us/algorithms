// Burrows-Wheeler transform: sort the rotations of a text and keep the last column; undo it with the LF mapping.
package topics.strings;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class BurrowsWheelerTransform {
    private BurrowsWheelerTransform() {}

    /** Ends the text; sorts before every letter and occurs nowhere else. */
    public static final char SENTINEL = '$';

    private static final int COUNT = 0, NEXT = 1; // the rows of the table of counts

    /**
     * Does the rotation that starts at a sort before the one that starts at b?
     *
     * <p>The two are compared character by character, wrapping around the end of the text.
     * The sentinel occurs once, so two different rotations always differ somewhere.
     */
    private static boolean rotationLess(TracedText text, int a, int b) {
        int n = text.size();
        for (int k = 0; k < n; k++) {
            if (!text.equal((a + k) % n, text, (b + k) % n)) return text.peek((a + k) % n) < text.peek((b + k) % n);
        }
        return false;
    }

    private static List<String> numbers(int n) {
        List<String> labels = new ArrayList<>();
        for (int j = 0; j < n; j++) labels.add(String.valueOf(j));
        return labels;
    }

    /** The start of every rotation, in sorted order of the rotations: an insertion sort. */
    public static TracedGrid sortRotations(TracedText text, Tracer t) {
        int n = text.size();
        TracedGrid order = t.table("order", List.of("start"), numbers(n));
        for (int j = 0; j < n; j++) order.set(0, j, j);
        for (int i = 1; i < n; i++) {
            int start = order.get(0, i);
            int j = i - 1;
            while (j >= 0) {
                int other = order.get(0, j);
                if (!rotationLess(text, start, other)) break;
                order.set(0, j + 1, other); // the larger rotation moves one place right
                j--;
            }
            order.set(0, j + 1, start);
        }
        return order;
    }

    /** Write out the sorted rotations, one row each, and read their last characters. */
    public static TracedText transform(TracedText text, TracedGrid order, Tracer t) {
        int n = text.size();
        String s = text.toString();
        List<TracedText> rows = new ArrayList<>();
        for (int j = 0; j < n; j++) {
            int start = order.get(0, j);
            TracedText row = t.text("row " + j, s.substring(start) + s.substring(0, start));
            row.align(text, 0);
            rows.add(row);
        }
        TracedText last = t.text("last", "");
        for (int j = 0; j < n; j++) {
            char ch = rows.get(j).get(n - 1);
            rows.get(j).mark(n - 1, "done");
            last.append(String.valueOf(ch));
        }
        return last;
    }

    /**
     * LF[j] is the row whose rotation is row j's rotation turned one step right.
     *
     * <p>That rotation starts with row j's last character. Rows that start with the same
     * character keep the order of the rows they come from, so LF[j] is where that
     * character's block of rows starts, plus the number of the same character above
     * row j in the last column: a counting sort of the last column.
     */
    public static TracedGrid lfMapping(TracedText last, Tracer t) {
        int n = last.size();
        StringBuilder distinct = new StringBuilder();
        last.toString().chars().distinct().sorted().forEach(ch -> distinct.append((char) ch));
        String alphabet = distinct.toString();
        List<String> labels = new ArrayList<>();
        for (char ch : alphabet.toCharArray()) labels.add(String.valueOf(ch));
        TracedGrid counts = t.table("counts", List.of("count", "next"), labels);
        for (int j = 0; j < n; j++) {
            int column = alphabet.indexOf(last.get(j));
            counts.set(COUNT, column, counts.value(COUNT, column) + 1);
        }
        int above = 0; // rows that start with a smaller character
        for (int column = 0; column < alphabet.length(); column++) {
            counts.set(NEXT, column, above);
            above += counts.get(COUNT, column);
        }
        TracedGrid lf = t.table("lf", List.of("LF"), numbers(n));
        for (int j = 0; j < n; j++) {
            int column = alphabet.indexOf(last.get(j));
            int row = counts.get(NEXT, column);
            lf.set(0, j, row);
            counts.set(NEXT, column, row + 1);
        }
        return lf;
    }

    /**
     * Rebuild the text from its last character backwards.
     *
     * <p>Row 0 starts with the sentinel, so its last character is the last letter of the text.
     * LF leads to the row that starts with that letter, whose last character comes before it.
     */
    public static String inverse(TracedText last, TracedGrid lf, Tracer t) {
        int n = last.size();
        TracedNodes decoded = t.nodes("decoded", "list");
        TracedNode head = null;
        int row = 0;
        for (int k = 0; k < n - 1; k++) {
            last.pointer("row", row);
            char ch = last.get(row);
            TracedNode node = decoded.create(ch, String.valueOf(ch));
            if (head != null) node.setNext(head); // each character goes in front of those after it
            head = node;
            row = lf.get(0, row);
        }
        last.pointer("row", -1);
        return spelled(head);
    }

    /** The characters of a list, untraced. */
    private static String spelled(TracedNode head) {
        StringBuilder text = new StringBuilder();
        for (TracedNode node = head; node != null; node = node.next()) text.append((char) node.peek());
        return text.toString();
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Last column");
        TracedText text = t.text("text", input.get("text").asString());
        text.append(String.valueOf(SENTINEL));
        TracedGrid order = sortRotations(text, t);
        TracedText last = transform(text, order, t);
        t.note("The transform is " + last + ": only this is stored");
        TracedGrid lf = lfMapping(last, t);
        String decoded = inverse(last, lf, t);
        t.note("Following LF from row 0 spelled the text from its end: " + decoded);
    }
}

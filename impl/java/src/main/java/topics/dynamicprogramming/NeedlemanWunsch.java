// Needleman-Wunsch: the best global alignment of two strings under match, mismatch and gap scores.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class NeedlemanWunsch {
    private NeedlemanWunsch() {}

    public static final char GAP = '-';

    /** Two strings lined up column by column, padded with '-' at the gaps. */
    public record Alignment(String top, String bottom) {}

    /** One label per row or column: an empty one for the empty prefix, then each character. */
    private static List<String> labels(String s) {
        List<String> labels = new ArrayList<>();
        labels.add("");
        for (char ch : s.toCharArray()) {
            labels.add(String.valueOf(ch));
        }
        return labels;
    }

    /** The score of a column that holds the characters x and y. */
    private static int pair(char x, char y, int match, int mismatch) {
        return x == y ? match : mismatch;
    }

    /**
     * Line up all of a with all of b for the highest score.
     *
     * <p>A column of two equal characters scores {@code match}, two different ones {@code mismatch},
     * and a character against a gap scores {@code gap} (usually negative).
     */
    public static Alignment align(String a, String b, int match, int mismatch, int gap, Tracer t) {
        int n = a.length(), m = b.length();
        TracedGrid score = t.table("score", labels(a), labels(b));
        for (int r = 0; r <= n; r++) {
            score.set(r, 0, r * gap); // the first r characters of a, all against gaps
        }
        for (int c = 1; c <= m; c++) {
            score.set(0, c, c * gap);
        }

        for (int r = 1; r <= n; r++) {
            for (int c = 1; c <= m; c++) {
                int column = pair(a.charAt(r - 1), b.charAt(c - 1), match, mismatch);
                int diagonal = score.get(r - 1, c - 1); // a[r - 1] against b[c - 1]
                int above = score.get(r - 1, c); // a[r - 1] against a gap
                int left = score.get(r, c - 1); // b[c - 1] against a gap
                score.set(r, c, Math.max(diagonal + column, Math.max(above + gap, left + gap)));
            }
        }
        t.set("score", score.value(n, m));

        // Walk back from the corner, each time to a neighbour the score came from.
        StringBuilder top = new StringBuilder();
        StringBuilder bottom = new StringBuilder();
        int i = n, j = m;
        score.mark(i, j, "path");
        while (i > 0 || j > 0) {
            int here = score.value(i, j);
            if (i > 0 && j > 0
                    && here == score.value(i - 1, j - 1) + pair(a.charAt(i - 1), b.charAt(j - 1), match, mismatch)) {
                top.append(a.charAt(i - 1));
                bottom.append(b.charAt(j - 1));
                i--;
                j--;
            } else if (i > 0 && here == score.value(i - 1, j) + gap) {
                top.append(a.charAt(i - 1));
                bottom.append(GAP);
                i--;
            } else {
                top.append(GAP);
                bottom.append(b.charAt(j - 1));
                j--;
            }
            score.mark(i, j, "path");
        }
        top.reverse();
        bottom.reverse();

        // Show the alignment, one string above the other.
        TracedText upper = t.text("aligned a", top.toString());
        TracedText lower = t.text("aligned b", bottom.toString());
        lower.align(upper, 0);
        for (int k = 0; k < top.length(); k++) {
            if (top.charAt(k) == bottom.charAt(k)) {
                upper.mark(k, "done");
                lower.mark(k, "done");
            } else if (top.charAt(k) != GAP && bottom.charAt(k) != GAP) {
                upper.mark(k, "rejected");
                lower.mark(k, "rejected");
            }
        }
        return new Alignment(top.toString(), bottom.toString());
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Match");
        t.legend("rejected", "Mismatch");
        align(input.get("a").asString(), input.get("b").asString(), input.get("match").asInt(),
                input.get("mismatch").asInt(), input.get("gap").asInt(), t);
    }
}

// Edit distance (Levenshtein): the fewest single-character edits that turn one string into another.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class EditDistance {
    private EditDistance() {}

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

    /**
     * Line a up with b using the fewest edits.
     *
     * <p>A column holding two equal characters is a match and costs nothing. Two different
     * characters are a replacement, a gap under a character is a deletion, and a gap above a
     * character is an insertion.
     */
    public static Alignment solve(String a, String b, Tracer t) {
        TracedGrid dp = t.table("dp", labels(a), labels(b));
        for (int r = 0; r <= a.length(); r++) {
            dp.set(r, 0, r); // delete all r characters
        }
        for (int c = 1; c <= b.length(); c++) {
            dp.set(0, c, c); // insert all c characters
        }

        for (int r = 1; r <= a.length(); r++) {
            for (int c = 1; c <= b.length(); c++) {
                if (a.charAt(r - 1) == b.charAt(c - 1)) {
                    int diagonal = dp.get(r - 1, c - 1);
                    dp.set(r, c, diagonal); // the characters match: no edit
                } else {
                    int diagonal = dp.get(r - 1, c - 1); // replace
                    int above = dp.get(r - 1, c); // delete
                    int left = dp.get(r, c - 1); // insert
                    dp.set(r, c, 1 + Math.min(diagonal, Math.min(above, left)));
                }
            }
        }
        t.set("distance", dp.value(a.length(), b.length()));

        // Walk back from the corner. Each step that costs an edit is on the path.
        StringBuilder top = new StringBuilder();
        StringBuilder bottom = new StringBuilder();
        int i = a.length();
        int j = b.length();
        while (i > 0 || j > 0) {
            if (i > 0 && j > 0 && a.charAt(i - 1) == b.charAt(j - 1)) {
                dp.mark(i, j, "visited"); // match: keep the character
                top.append(a.charAt(i - 1));
                bottom.append(b.charAt(j - 1));
                i--;
                j--;
            } else if (i > 0 && j > 0 && dp.value(i, j) == dp.value(i - 1, j - 1) + 1) {
                dp.mark(i, j, "path"); // replace a[i - 1] with b[j - 1]
                top.append(a.charAt(i - 1));
                bottom.append(b.charAt(j - 1));
                i--;
                j--;
            } else if (i > 0 && dp.value(i, j) == dp.value(i - 1, j) + 1) {
                dp.mark(i, j, "path"); // delete a[i - 1]
                top.append(a.charAt(i - 1));
                bottom.append(GAP);
                i--;
            } else {
                dp.mark(i, j, "path"); // insert b[j - 1]
                top.append(GAP);
                bottom.append(b.charAt(j - 1));
                j--;
            }
        }
        return new Alignment(top.reverse().toString(), bottom.reverse().toString());
    }

    public static void run(Json input, Tracer t) {
        solve(input.get("a").asString(), input.get("b").asString(), t);
    }
}

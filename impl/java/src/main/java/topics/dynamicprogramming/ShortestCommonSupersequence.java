// Shortest common supersequence: the shortest string that contains two strings as subsequences.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ShortestCommonSupersequence {
    private ShortestCommonSupersequence() {}

    /** One label per row or column: each character, then an empty one for the empty suffix. */
    private static List<String> labels(String s) {
        List<String> labels = new ArrayList<>();
        for (char ch : s.toCharArray()) {
            labels.add(String.valueOf(ch));
        }
        labels.add("");
        return labels;
    }

    /**
     * Return a shortest string that has both a and b as subsequences.
     *
     * <p>Characters the two share in a longest common subsequence are written once; every other
     * character is written on its own. So the answer is len(a) + len(b) - LCS characters long.
     */
    public static String solve(String a, String b, Tracer t) {
        int n = a.length(), m = b.length();
        // lcs[i][j]: the longest common subsequence of the suffixes a[i:] and b[j:]. The last row and
        // column stand for an empty suffix.
        TracedGrid lcs = t.table("lcs", labels(a), labels(b));
        for (int r = 0; r <= n; r++) {
            lcs.set(r, m, 0);
        }
        for (int c = 0; c < m; c++) {
            lcs.set(n, c, 0);
        }
        for (int r = n - 1; r >= 0; r--) {
            for (int c = m - 1; c >= 0; c--) {
                if (a.charAt(r) == b.charAt(c)) {
                    int diagonal = lcs.get(r + 1, c + 1);
                    lcs.set(r, c, diagonal + 1);
                } else {
                    int below = lcs.get(r + 1, c);
                    int right = lcs.get(r, c + 1);
                    lcs.set(r, c, Math.max(below, right));
                }
            }
        }
        t.set("lcs", lcs.value(0, 0));

        // Walk forward from the top-left corner, writing the supersequence as we go.
        TracedText first = t.text("a", a);
        TracedText second = t.text("b", b);
        TracedText out = t.text("result", "");
        int i = 0, j = 0;
        while (i < n || j < m) {
            lcs.mark(i, j, "path");
            if (i < n && j < m && a.charAt(i) == b.charAt(j)) {
                out.append(String.valueOf(a.charAt(i))); // a shared character, written once for both
                out.mark(out.size() - 1, "path");
                first.mark(i, "path");
                second.mark(j, "path");
                i++;
                j++;
            } else if (j == m || (i < n && lcs.value(i + 1, j) >= lcs.value(i, j + 1))) {
                out.append(String.valueOf(a.charAt(i))); // a[i] is not in the common part that is left: write it alone
                first.mark(i, "visited");
                i++;
            } else {
                out.append(String.valueOf(b.charAt(j)));
                second.mark(j, "visited");
                j++;
            }
        }
        lcs.mark(n, m, "path");
        t.set("length", out.size());
        return out.toString();
    }

    public static void run(Json input, Tracer t) {
        solve(input.get("a").asString(), input.get("b").asString(), t);
    }
}

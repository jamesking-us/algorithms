// Longest common subsequence: fill a table of answers for every pair of prefixes.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class LongestCommonSubsequence {
    private LongestCommonSubsequence() {}

    /** One label per row or column: an empty one for the empty prefix, then each character. */
    private static List<String> labels(String s) {
        List<String> labels = new ArrayList<>();
        labels.add("");
        for (char ch : s.toCharArray()) {
            labels.add(String.valueOf(ch));
        }
        return labels;
    }

    /** Return a longest string that is a subsequence of both a and b. */
    public static String solve(String a, String b, Tracer t) {
        TracedGrid dp = t.table("dp", labels(a), labels(b));
        for (int r = 0; r <= a.length(); r++) {
            dp.set(r, 0, 0); // an empty prefix shares nothing
        }
        for (int c = 1; c <= b.length(); c++) {
            dp.set(0, c, 0);
        }

        for (int r = 1; r <= a.length(); r++) {
            for (int c = 1; c <= b.length(); c++) {
                if (a.charAt(r - 1) == b.charAt(c - 1)) {
                    int diagonal = dp.get(r - 1, c - 1);
                    dp.set(r, c, diagonal + 1);
                } else {
                    int above = dp.get(r - 1, c);
                    int left = dp.get(r, c - 1);
                    dp.set(r, c, Math.max(above, left));
                }
            }
        }

        // Walk back from the corner to read off one answer.
        StringBuilder result = new StringBuilder();
        int i = a.length();
        int j = b.length();
        while (i > 0 && j > 0) {
            if (a.charAt(i - 1) == b.charAt(j - 1)) {
                dp.mark(i, j, "path");
                result.append(a.charAt(i - 1));
                i--;
                j--;
            } else if (dp.value(i - 1, j) >= dp.value(i, j - 1)) {
                dp.mark(i, j, "visited");
                i--;
            } else {
                dp.mark(i, j, "visited");
                j--;
            }
        }
        String answer = result.reverse().toString();
        t.set("answer", answer);
        return answer;
    }

    public static void run(Json input, Tracer t) {
        solve(input.get("a").asString(), input.get("b").asString(), t);
    }
}

// Longest common substring: the longest run of characters that appears, unbroken, in both strings.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class LongestCommonSubstring {
    private LongestCommonSubstring() {}

    /** One label per row or column: an empty one for the empty prefix, then each character. */
    private static List<String> labels(String s) {
        List<String> labels = new ArrayList<>();
        labels.add("");
        for (char ch : s.toCharArray()) {
            labels.add(String.valueOf(ch));
        }
        return labels;
    }

    /** Return a longest string that is a substring of both a and b; the first found if several tie. */
    public static String solve(String a, String b, Tracer t) {
        TracedGrid dp = t.table("dp", labels(a), labels(b)); // dp[i][j]: the longest common run ending at a[i-1] and b[j-1]
        for (int i = 0; i <= a.length(); i++) {
            dp.set(i, 0, 0); // an empty prefix ends no run
        }
        for (int j = 1; j <= b.length(); j++) {
            dp.set(0, j, 0);
        }

        int best = 0;
        int bestI = 0;
        int bestJ = 0;
        for (int i = 1; i <= a.length(); i++) {
            for (int j = 1; j <= b.length(); j++) {
                if (a.charAt(i - 1) == b.charAt(j - 1)) {
                    int diagonal = dp.get(i - 1, j - 1);
                    dp.set(i, j, diagonal + 1); // the run ending one step back grows by this character
                    if (diagonal + 1 > best) {
                        if (best > 0) {
                            dp.mark(bestI, bestJ, "idle");
                        }
                        best = diagonal + 1;
                        bestI = i;
                        bestJ = j;
                        dp.mark(i, j, "target");
                        t.set("longest", best);
                    }
                } else {
                    dp.set(i, j, 0); // a mismatch breaks every run here
                }
            }
        }

        if (best == 0) {
            t.note("The strings share no character, so the longest common substring is empty");
        }
        // The run is the diagonal that ends at the best cell.
        for (int k = 0; k < best; k++) {
            dp.mark(bestI - k, bestJ - k, "path");
        }
        String answer = a.substring(bestI - best, bestI);
        t.set("answer", answer);
        return answer;
    }

    public static void run(Json input, Tracer t) {
        solve(input.get("a").asString(), input.get("b").asString(), t);
    }
}

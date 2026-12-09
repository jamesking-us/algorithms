// Longest palindromic subsequence: fill a table of answers for every substring, shortest first.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class LongestPalindromicSubsequence {
    private LongestPalindromicSubsequence() {}

    /** One label per character. */
    private static List<String> labels(String s) {
        List<String> labels = new ArrayList<>();
        for (char ch : s.toCharArray()) {
            labels.add(String.valueOf(ch));
        }
        return labels;
    }

    /** Return a longest subsequence of s that reads the same forwards and backwards. */
    public static String solve(String s, Tracer t) {
        int n = s.length();
        TracedText text = t.text("text", s);
        TracedGrid dp = t.table("dp", labels(s), labels(s)); // dp[i][j]: the longest palindromic subsequence of s[i..j]
        for (int i = 0; i < n; i++) {
            dp.set(i, i, 1); // one character is a palindrome on its own
        }

        for (int length = 2; length <= n; length++) {
            t.set("length", length);
            for (int i = 0; i + length <= n; i++) {
                int j = i + length - 1;
                text.range("window", i, j);
                if (text.equal(i, text, j)) {
                    if (length == 2) {
                        dp.set(i, j, 2); // two equal characters with nothing between them
                    } else {
                        int inside = dp.get(i + 1, j - 1);
                        dp.set(i, j, inside + 2); // the two ends wrap the best palindrome inside
                    }
                } else {
                    int below = dp.get(i + 1, j); // leave out the first character
                    int left = dp.get(i, j - 1); // leave out the last character
                    dp.set(i, j, Math.max(below, left));
                }
            }
        }
        text.range("window", 1, 0);
        if (n == 0) {
            return "";
        }
        t.set("longest", dp.value(0, n - 1));

        // Walk back from the top right corner: matching ends are kept, other characters dropped.
        StringBuilder front = new StringBuilder();
        String middle = "";
        int i = 0;
        int j = n - 1;
        while (i <= j) {
            if (i == j) {
                dp.mark(i, j, "path");
                text.mark(i, "path");
                middle = String.valueOf(s.charAt(i));
                break;
            }
            if (s.charAt(i) == s.charAt(j)) {
                dp.mark(i, j, "path");
                text.mark(i, "path");
                text.mark(j, "path");
                front.append(s.charAt(i));
                i++;
                j--;
            } else if (dp.value(i + 1, j) >= dp.value(i, j - 1)) {
                dp.mark(i, j, "visited");
                text.mark(i, "rejected");
                i++;
            } else {
                dp.mark(i, j, "visited");
                text.mark(j, "rejected");
                j--;
            }
        }
        String half = front.toString();
        String answer = half + middle + new StringBuilder(half).reverse();
        t.set("answer", answer);
        return answer;
    }

    public static void run(Json input, Tracer t) {
        solve(input.get("text").asString(), t);
    }
}

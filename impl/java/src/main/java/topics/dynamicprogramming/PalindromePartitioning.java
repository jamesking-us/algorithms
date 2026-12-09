// Palindrome partitioning: cut a string into the fewest pieces that each read the same both ways.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class PalindromePartitioning {
    private PalindromePartitioning() {}

    /** One label per character. */
    private static List<String> labels(String s) {
        List<String> labels = new ArrayList<>();
        for (char ch : s.toCharArray()) {
            labels.add(String.valueOf(ch));
        }
        return labels;
    }

    /** Return the pieces of a split of s into palindromes that uses the fewest cuts. */
    public static List<String> solve(String s, Tracer t) {
        int n = s.length();
        TracedText text = t.text("text", s);
        TracedGrid palindrome = t.table("palindrome", labels(s), labels(s)); // palindrome[i][j]: 1 if s[i..j] is a palindrome
        TracedGrid cuts = t.table("cuts", List.of("fewest"), labels(s)); // cuts[j]: the fewest cuts that split s[0..j] into palindromes
        int[] start = new int[n]; // where the last piece of that best split begins

        // A substring is a palindrome when its ends match and what lies between them is one.
        for (int length = 1; length <= n; length++) {
            for (int i = 0; i + length <= n; i++) {
                int j = i + length - 1;
                if (!text.equal(i, text, j)) {
                    palindrome.set(i, j, 0);
                } else if (length <= 2) {
                    palindrome.set(i, j, 1); // nothing lies between the ends
                } else {
                    int inside = palindrome.get(i + 1, j - 1);
                    palindrome.set(i, j, inside);
                }
            }
        }

        // The last piece of a split of s[0..j] is some palindrome s[i..j]; before it comes a shorter prefix.
        for (int j = 0; j < n; j++) {
            text.range("piece", 0, j);
            int whole = palindrome.get(0, j);
            if (whole == 1) {
                cuts.set(0, j, 0); // the whole prefix is a palindrome: no cut needed
                continue;
            }
            int best = -1;
            for (int i = 1; i <= j; i++) {
                text.range("piece", i, j);
                if (palindrome.get(i, j) == 1) {
                    int before = cuts.get(0, i - 1);
                    if (best == -1 || before + 1 < best) {
                        best = before + 1;
                        start[j] = i;
                    }
                }
            }
            cuts.set(0, j, best);
        }
        text.range("piece", 1, 0);
        List<String> pieces = new ArrayList<>();
        if (n == 0) {
            return pieces;
        }
        t.set("fewest cuts", cuts.value(0, n - 1));

        // Walk back: each step takes off the last piece of the best split.
        int j = n - 1;
        while (j >= 0) {
            int i = start[j];
            cuts.mark(0, j, "path");
            palindrome.mark(i, j, "path");
            pieces.add(s.substring(i, j + 1));
            j = i - 1;
        }
        Collections.reverse(pieces);
        t.set("pieces", String.join(" | ", pieces));
        return pieces;
    }

    public static void run(Json input, Tracer t) {
        solve(input.get("text").asString(), t);
    }
}

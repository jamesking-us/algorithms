// Manacher: the longest palindromic substring in linear time, by reusing the palindromes already found.
package topics.strings;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Manacher {
    private Manacher() {}

    /** Any character will do: separators are only ever compared with separators. */
    public static final char SEPARATOR = '#';

    /** One column label per character. */
    private static List<String> characters(String s) {
        List<String> labels = new ArrayList<>();
        for (char ch : s.toCharArray()) {
            labels.add(String.valueOf(ch));
        }
        return labels;
    }

    /**
     * The longest substring of the text that reads the same in both directions; the first, if several.
     *
     * <p>The work is done on the text with a separator before, between and after its characters:
     * ABBA becomes #A#B#B#A#. There every palindrome has odd length and a single centre, on a
     * letter or on a separator, and its radius is the length of the palindrome in the text.
     */
    public static String longestPalindrome(String text, Tracer t) {
        StringBuilder padded = new StringBuilder().append(SEPARATOR);
        for (char ch : text.toCharArray()) {
            padded.append(ch).append(SEPARATOR);
        }
        TracedText s = t.text("text", padded.toString());
        int n = s.size();
        TracedGrid radius = t.table("radius", List.of("radius"), characters(s.toString()));
        int centre = 0; // of the palindromes found so far, the one that reaches furthest right
        int right = 0; // is s[2 * centre - right .. right]
        int best = 0; // the centre with the largest radius
        for (int i = 0; i < n; i++) {
            s.pointer("i", i);
            int r = 0;
            if (i < right) {
                // Inside that palindrome, i is the mirror image of 2 * centre - i.
                int mirrored = radius.get(0, 2 * centre - i);
                if (mirrored < right - i) {
                    radius.set(0, i, mirrored); // the mirrored palindrome fits inside: nothing to compare
                    continue;
                }
                r = right - i; // it reaches the edge: at least this much, maybe more
            }
            while (i - r - 1 >= 0 && i + r + 1 < n && s.equal(i - r - 1, s, i + r + 1)) r++;
            radius.set(0, i, r);
            if (i + r > right) {
                centre = i;
                right = i + r;
                s.range("palindrome", centre - r, right);
                s.pointer("centre", centre);
            }
            if (r > radius.value(0, best)) best = i;
        }
        int length = radius.value(0, best);
        for (int k = best - length + 1; k < best + length; k += 2) { // the letters between the separators
            s.mark(k, "path");
        }
        int start = (best - length) / 2; // back from positions with separators to positions in the text
        String answer = text.substring(start, start + length);
        t.set("longest palindrome", answer);
        return answer;
    }

    public static void run(Json input, Tracer t) {
        longestPalindrome(input.get("text").asString(), t);
    }
}

// Boyer-Moore: compare from the pattern's right end, then slide by the larger of two rules, bad character and good suffix.
package topics.strings;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.stream.Collectors;

public final class BoyerMoore {
    private BoyerMoore() {}

    /** The rows of the good-suffix table: one column for each position of the pattern. */
    public static final int SUFFIX = 0, SHIFT = 1;

    /** The characters of the pattern, each once, in order of first appearance. */
    public static String distinctCharacters(TracedText pattern) {
        StringBuilder seen = new StringBuilder();
        for (int k = 0; k < pattern.size(); k++) {
            if (seen.indexOf(String.valueOf(pattern.peek(k))) < 0) seen.append(pattern.peek(k));
        }
        return seen.toString();
    }

    /** The table column for a character: its own, or the last one if the pattern does not contain it. */
    private static int columnOf(String alphabet, char ch) {
        int index = alphabet.indexOf(ch);
        return index >= 0 ? index : alphabet.length();
    }

    /** Where each character occurs last in the pattern; -1 for a character it does not contain. */
    public static TracedGrid badCharacterTable(TracedText pattern, String alphabet, Tracer t) {
        List<String> labels = new ArrayList<>();
        for (char ch : alphabet.toCharArray()) labels.add(String.valueOf(ch));
        labels.add("other");
        TracedGrid last = t.table("last", List.of("last"), labels);
        last.set(0, alphabet.length(), -1);
        for (int k = 0; k < pattern.size(); k++) {
            char ch = pattern.get(k);
            last.set(0, columnOf(alphabet, ch), k); // a later occurrence overwrites an earlier one
        }
        return last;
    }

    /**
     * How far the pattern may slide when the comparison fails at position j, after the part right of j matched.
     *
     * <p>Row {@code suffix} holds, for each position i, the length of the longest stretch ending at i
     * that is also a suffix of the pattern. Row {@code shift} is worked out from it.
     */
    public static TracedGrid goodSuffixTable(TracedText pattern, Tracer t) {
        int m = pattern.size();
        List<String> labels = new ArrayList<>();
        for (char ch : pattern.toString().toCharArray()) labels.add(String.valueOf(ch));
        TracedGrid table = t.table("good suffix", List.of("suffix", "shift"), labels);
        table.set(SUFFIX, m - 1, m);
        for (int i = m - 2; i >= 0; i--) {
            int length = 0; // compared directly; it can be done in linear time, as for the Z algorithm
            while (length <= i && pattern.equal(i - length, pattern, m - 1 - length)) length++;
            table.set(SUFFIX, i, length);
        }

        // No other copy of the matched part: slide until the longest prefix of the pattern that is
        // also a suffix of it (a border) lines up with the end of the matched part, or past it all.
        int j = 0;
        for (int border = m - 1; border >= 0; border--) {
            if (border == 0 || table.get(SUFFIX, border - 1) == border) {
                while (j < m - border) { // the matched part, m - 1 - j characters, is at least as long as the border
                    table.set(SHIFT, j, m - border);
                    j++;
                }
            }
        }

        // Another copy of the matched suffix ends at i: slide it under the text that matched.
        // Copies nearer the end come later and give smaller shifts, so they win.
        for (int i = 0; i < m - 1; i++) {
            int length = table.get(SUFFIX, i);
            table.set(SHIFT, m - 1 - length, m - 1 - i);
        }
        return table;
    }

    /** Every position of the text at which the pattern occurs. */
    public static List<Integer> findAll(
            TracedText text, TracedText pattern, String alphabet, TracedGrid last, TracedGrid good, Tracer t) {
        int n = text.size();
        int m = pattern.size();
        List<Integer> found = new ArrayList<>();
        int start = 0;
        while (start + m <= n) {
            pattern.align(text, start);
            int j = m - 1;
            while (j >= 0 && text.equal(start + j, pattern, j)) j--; // right to left
            if (j < 0) {
                found.add(start);
                for (int i = start; i < start + m; i++) text.mark(i, "done");
                t.set("matches", found.stream().map(String::valueOf).collect(Collectors.joining(", ")));
                start += good.get(SHIFT, 0);
                continue;
            }
            // The text character that failed: line it up with its last occurrence in the pattern.
            char ch = text.get(start + j);
            int badShift = j - last.get(0, columnOf(alphabet, ch)); // zero or negative if that occurrence is to the right
            int goodShift = good.get(SHIFT, j);
            t.set("bad character", badShift);
            t.set("good suffix", goodShift);
            start += Math.max(badShift, goodShift);
        }
        return found;
    }

    public static void run(Json input, Tracer t) {
        TracedText text = t.text("text", input.get("text").asString());
        TracedText pattern = t.text("pattern", input.get("pattern").asString());
        String alphabet = distinctCharacters(pattern);
        TracedGrid last = badCharacterTable(pattern, alphabet, t);
        TracedGrid good = goodSuffixTable(pattern, t);
        List<Integer> found = findAll(text, pattern, alphabet, last, good, t);
        if (found.isEmpty()) t.note("The pattern does not occur in the text");
    }
}

// Boyer-Moore-Horspool: compare from the pattern's right end, and let one text character say how far to slide.
package topics.strings;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.stream.Collectors;

public final class BoyerMooreHorspool {
    private BoyerMooreHorspool() {}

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

    /**
     * How far the pattern may slide when a given character of the text is under its last position.
     *
     * <p>A character that occurs in the pattern, not counting the pattern's last position, slides
     * the pattern until its rightmost such occurrence is under that text character. Any other
     * character lets the pattern slide past it: the whole length.
     */
    public static TracedGrid shiftTable(TracedText pattern, String alphabet, Tracer t) {
        int m = pattern.size();
        List<String> labels = new ArrayList<>();
        for (char ch : alphabet.toCharArray()) {
            labels.add(String.valueOf(ch));
        }
        labels.add("other");
        TracedGrid shift = t.table("shift", List.of("shift"), labels);
        for (int column = 0; column < labels.size(); column++) {
            shift.set(0, column, m);
        }
        for (int k = 0; k < m - 1; k++) {
            char ch = pattern.get(k);
            shift.set(0, columnOf(alphabet, ch), m - 1 - k); // a later occurrence overwrites an earlier one
        }
        return shift;
    }

    /** Every position of the text at which the pattern occurs. */
    public static List<Integer> findAll(
            TracedText text, TracedText pattern, String alphabet, TracedGrid shift, Tracer t) {
        int n = text.size();
        int m = pattern.size();
        List<Integer> found = new ArrayList<>();
        int start = 0;
        while (start + m <= n) {
            pattern.align(text, start);
            int k = m - 1;
            while (k >= 0 && text.equal(start + k, pattern, k)) k--; // right to left
            if (k < 0) {
                found.add(start);
                for (int i = start; i < start + m; i++) text.mark(i, "done");
                t.set("matches", found.stream().map(String::valueOf).collect(Collectors.joining(", ")));
            }
            char last = text.get(start + m - 1); // the text character under the pattern's last position
            start += shift.get(0, columnOf(alphabet, last));
        }
        return found;
    }

    public static void run(Json input, Tracer t) {
        TracedText text = t.text("text", input.get("text").asString());
        TracedText pattern = t.text("pattern", input.get("pattern").asString());
        String alphabet = distinctCharacters(pattern);
        TracedGrid shift = shiftTable(pattern, alphabet, t);
        List<Integer> found = findAll(text, pattern, alphabet, shift, t);
        if (found.isEmpty()) t.note("The pattern does not occur in the text");
    }
}

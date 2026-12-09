// Knuth-Morris-Pratt: find a pattern without ever moving backwards in the text.
package topics.strings;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.stream.Collectors;

public final class KnuthMorrisPratt {
    private KnuthMorrisPratt() {}

    /** One column label per character. */
    private static List<String> characters(String s) {
        List<String> labels = new ArrayList<>();
        for (char ch : s.toCharArray()) {
            labels.add(String.valueOf(ch));
        }
        return labels;
    }

    /**
     * For every prefix of the pattern, the length of its longest border.
     *
     * <p>A border of a string is a proper prefix of it that is also a suffix of it: ABAB has the
     * border AB. Entry k of the table is about the prefix that ends at pattern[k].
     */
    public static TracedGrid failureFunction(TracedText pattern, Tracer t) {
        int m = pattern.size();
        TracedGrid failure = t.table("failure", List.of("border"), characters(pattern.toString()));
        failure.set(0, 0, 0); // one character has no proper prefix
        int length = 0; // the border of pattern[0..k-1] that pattern[k] may extend
        int k = 1;
        while (k < m) {
            if (pattern.equal(k, pattern, length)) {
                length++;
                failure.set(0, k, length);
                k++;
                pattern.range("prefix", 0, length - 1);
                pattern.range("suffix", k - length, k - 1);
            } else if (length > 0) {
                length = failure.get(0, length - 1); // try the next shorter border
                pattern.range("prefix", 0, length - 1);
                pattern.range("suffix", k - length, k - 1);
            } else {
                failure.set(0, k, 0);
                k++;
            }
        }
        if (length > 0) {
            pattern.range("prefix", 0, -1);
            pattern.range("suffix", 0, -1);
        }
        return failure;
    }

    /** Every position of the text at which the pattern occurs. */
    public static List<Integer> findAll(TracedText text, TracedText pattern, TracedGrid failure, Tracer t) {
        int n = text.size();
        int m = pattern.size();
        List<Integer> found = new ArrayList<>();
        int i = 0; // the next character of the text to look at; it never moves back
        int j = 0; // how many characters of the pattern match the text just before i
        text.pointer("i", i);
        pattern.pointer("j", j);
        while (n - i >= m - j) { // the rest of the pattern still fits in the rest of the text
            pattern.align(text, i - j);
            while (j < m && text.equal(i, pattern, j)) {
                i++;
                j++;
                text.pointer("i", i);
                pattern.pointer("j", j);
            }
            if (j == m) {
                found.add(i - m);
                for (int position = i - m; position < i; position++) text.mark(position, "done");
                t.set("matches", found.stream().map(String::valueOf).collect(Collectors.joining(", ")));
            }
            if (j > 0) {
                j = failure.get(0, j - 1); // what matched ends with a border: keep that much
                pattern.pointer("j", j);
            } else {
                i++; // not even the first character matched
                text.pointer("i", i);
            }
        }
        return found;
    }

    public static void run(Json input, Tracer t) {
        TracedText text = t.text("text", input.get("text").asString());
        TracedText pattern = t.text("pattern", input.get("pattern").asString());
        TracedGrid failure = failureFunction(pattern, t);
        List<Integer> found = findAll(text, pattern, failure, t);
        if (found.isEmpty()) t.note("The pattern does not occur in the text");
    }
}

// Z algorithm: for every position of a string, how far the text from there on agrees with the string's start.
package topics.strings;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.stream.Collectors;

public final class ZAlgorithm {
    private ZAlgorithm() {}

    /** Must occur in neither the pattern nor the text. */
    public static final char SEPARATOR = '$';

    /** One column label per character. */
    private static List<String> characters(String s) {
        List<String> labels = new ArrayList<>();
        for (char ch : s.toCharArray()) {
            labels.add(String.valueOf(ch));
        }
        return labels;
    }

    /**
     * z[i] is the length of the longest stretch starting at i that is also a prefix of s.
     *
     * <p>z[0] is left empty: the whole string agrees with itself and that says nothing.
     */
    public static TracedGrid zArray(TracedText s, Tracer t) {
        int n = s.size();
        TracedGrid z = t.table("z", List.of("z"), characters(s.toString()));
        int left = 0; // the Z-box s[left..right] is a copy of the prefix s[0..right-left],
        int right = 0; // and of all such copies found so far it is the one that reaches furthest right
        for (int i = 1; i < n; i++) {
            s.pointer("i", i);
            int length = 0;
            if (i <= right) {
                // Inside the box, position i looks like position i - left of the prefix.
                int mirrored = z.get(0, i - left);
                if (mirrored < right - i + 1) {
                    z.set(0, i, mirrored); // that stretch ends inside the box: nothing to compare
                    continue;
                }
                length = right - i + 1; // it reaches the end of the box: carry on from there
            }
            while (i + length < n && s.equal(length, s, i + length)) length++;
            z.set(0, i, length);
            if (length > 0 && i + length - 1 > right) {
                left = i;
                right = i + length - 1;
                s.range("box", left, right);
                s.range("prefix", 0, right - left);
            }
        }
        return z;
    }

    /** Every position of the text at which the pattern occurs. */
    public static List<Integer> findAll(String text, String pattern, Tracer t) {
        int m = pattern.length();
        TracedText s = t.text("string", pattern + SEPARATOR + text);
        TracedGrid z = zArray(s, t);
        List<Integer> found = new ArrayList<>();
        for (int i = m + 1; i < s.size(); i++) {
            if (z.value(0, i) == m) { // the whole pattern is repeated here
                found.add(i - m - 1);
                for (int k = i; k < i + m; k++) s.mark(k, "done");
                t.set("matches", found.stream().map(String::valueOf).collect(Collectors.joining(", ")));
            }
        }
        return found;
    }

    public static void run(Json input, Tracer t) {
        String text = input.get("text").asString();
        if (input.has("pattern")) {
            List<Integer> found = findAll(text, input.get("pattern").asString(), t);
            if (found.isEmpty()) t.note("The pattern does not occur in the text");
        } else {
            zArray(t.text("string", text), t);
        }
    }
}

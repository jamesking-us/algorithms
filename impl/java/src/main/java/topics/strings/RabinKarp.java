// Rabin-Karp: compare one number per position, a rolling hash, and characters only when the numbers agree.
package topics.strings;

import algoviz.Json;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.stream.Collectors;

public final class RabinKarp {
    private RabinKarp() {}

    /** A string is read as a number with one base-256 digit per character. */
    public static final int BASE = 256;

    /** A small prime: the hashes stay readable, and now and then two strings share one. */
    public static final int MODULUS = 101;

    /** The first {@code length} characters, read as a number in base BASE, modulo MODULUS. */
    public static int hashOf(TracedText s, int length) {
        int value = 0;
        for (int k = 0; k < length; k++) {
            value = (value * BASE + s.get(k)) % MODULUS;
        }
        return value;
    }

    /** Every position of the text at which the pattern occurs. */
    public static List<Integer> findAll(TracedText text, TracedText pattern, Tracer t) {
        int n = text.size();
        int m = pattern.size();
        List<Integer> found = new ArrayList<>();
        if (m > n) return found;
        int high = 1; // the weight of a window's first character: BASE^(m-1) mod MODULUS
        for (int k = 0; k < m - 1; k++) high = high * BASE % MODULUS;
        int target = hashOf(pattern, m);
        t.set("pattern hash", target);
        int window = hashOf(text, m);
        int spurious = 0;
        for (int start = 0; start + m <= n; start++) {
            text.range("window", start, start + m - 1);
            t.set("window hash", window);
            if (window == target) {
                // Equal hashes only say that the strings may be equal: compare them.
                pattern.align(text, start);
                int matched = 0;
                while (matched < m && text.equal(start + matched, pattern, matched)) matched++;
                if (matched == m) {
                    found.add(start);
                    for (int i = start; i < start + m; i++) text.mark(i, "done");
                    t.set("matches", found.stream().map(String::valueOf).collect(Collectors.joining(", ")));
                } else {
                    spurious++;
                    t.set("spurious hits", spurious);
                }
            }
            if (start + m < n) {
                // Roll the hash: take out the character that leaves the window, bring in the next one.
                int leaving = text.get(start);
                int entering = text.get(start + m);
                window = (window + MODULUS - leaving * high % MODULUS) % MODULUS;
                window = (window * BASE + entering) % MODULUS;
            }
        }
        return found;
    }

    public static void run(Json input, Tracer t) {
        TracedText text = t.text("text", input.get("text").asString());
        TracedText pattern = t.text("pattern", input.get("pattern").asString());
        List<Integer> found = findAll(text, pattern, t);
        if (found.isEmpty()) t.note("The pattern does not occur in the text");
    }
}

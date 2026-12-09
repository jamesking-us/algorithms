// Naive pattern matching: try the pattern at every position of the text, one after another.
package topics.strings;

import algoviz.Json;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.stream.Collectors;

public final class NaivePatternMatching {
    private NaivePatternMatching() {}

    /** Every position of the text at which the pattern occurs. */
    public static List<Integer> findAll(TracedText text, TracedText pattern, Tracer t) {
        int n = text.size();
        int m = pattern.size();
        List<Integer> found = new ArrayList<>();
        for (int start = 0; start + m <= n; start++) {
            pattern.align(text, start);
            int matched = 0;
            while (matched < m && text.equal(start + matched, pattern, matched)) matched++;
            if (matched == m) {
                found.add(start);
                for (int i = start; i < start + m; i++) text.mark(i, "done");
                t.set("matches", found.stream().map(String::valueOf).collect(Collectors.joining(", ")));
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

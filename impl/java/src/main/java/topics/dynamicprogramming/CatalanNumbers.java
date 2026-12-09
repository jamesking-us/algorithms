// Catalan numbers: count the ways to write n matching pairs of brackets, from the counts for fewer pairs.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class CatalanNumbers {
    private CatalanNumbers() {}

    /**
     * Every sequence of matching brackets with this many pairs, written as "(" inside ")" after. They come grouped
     * by how many pairs the first bracket encloses, as in the recurrence.
     */
    public static List<String> bracketSequences(int pairs) {
        List<String> found = new ArrayList<>();
        if (pairs == 0) {
            found.add("");
            return found;
        }
        for (int inside = 0; inside < pairs; inside++) {
            for (String a : bracketSequences(inside)) {
                for (String b : bracketSequences(pairs - 1 - inside)) {
                    found.add("(" + a + ")" + b);
                }
            }
        }
        return found;
    }

    /** Return C(n), the number of sequences of n matching bracket pairs, and list the sequences of `listed` pairs. */
    public static int solve(int n, int listed, Tracer t) {
        List<String> sizes = new ArrayList<>();
        for (int m = 0; m <= n; m++) {
            sizes.add(String.valueOf(m));
        }
        TracedGrid numbers = t.table("catalan", List.of("C"), sizes); // catalan[m]: C(m)
        List<String> pairLabels = new ArrayList<>();
        for (int m = 1; m <= n; m++) {
            pairLabels.add(m == 1 ? "1 pair" : m + " pairs");
        }
        TracedGrid terms = t.table("terms", pairLabels, sizes.subList(0, n));
        // terms[m - 1][i]: the sequences of m pairs whose first bracket encloses i pairs, C(i) * C(m - 1 - i)
        numbers.set(0, 0, 1); // one sequence with no brackets: the empty one

        for (int m = 1; m <= n; m++) {
            int total = 0;
            for (int i = 0; i < m; i++) {
                int inside = numbers.get(0, i); // what the first bracket encloses
                int after = numbers.get(0, m - 1 - i); // what follows it
                terms.set(m - 1, i, inside * after);
                total += inside * after;
            }
            numbers.set(0, m, total);
        }
        t.set("C(" + n + ")", numbers.value(0, n));

        // Write out the sequences of `listed` pairs, one group of the recurrence at a time.
        for (int pairsInside = 0; pairsInside < listed; pairsInside++) {
            int pairsAfter = listed - 1 - pairsInside;
            TracedText group = t.text("(" + pairsInside + ")" + pairsAfter, ""); // named after its shape: ( inside ) after
            terms.mark(listed - 1, pairsInside, "active");
            for (String a : bracketSequences(pairsInside)) {
                for (String b : bracketSequences(pairsAfter)) {
                    String separator = group.size() == 0 ? "" : " ";
                    group.append(separator + "(" + a + ")" + b);
                }
            }
            terms.mark(listed - 1, pairsInside, "done");
        }
        return numbers.value(0, n);
    }

    public static void run(Json input, Tracer t) {
        solve(input.get("n").asInt(), input.get("list").asInt(), t);
    }
}

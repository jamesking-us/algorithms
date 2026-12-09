// Suffix array: the suffixes of a text in sorted order, built by prefix doubling, with Kasai's LCP array and a search.
package topics.strings;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.stream.Collectors;

public final class SuffixArray {
    private SuffixArray() {}

    public static final int RANK = 0, NEXT = 1; // the rows of the table of keys: one column for each position of the text
    public static final int SA = 0, LCP = 1; // the rows of the table of sorted suffixes: one column for each place in the order

    /** The two tables the suffix array is kept in. */
    public record Tables(TracedGrid keys, TracedGrid order) {}

    /**
     * Sort the suffixes of a non-empty text by prefix doubling.
     *
     * <p>Returns two tables. Row {@code sa} of the second lists the starting positions of the suffixes
     * in sorted order; row {@code rank} of the first ends as its inverse, the place of every suffix
     * in that order.
     */
    public static Tables suffixArray(TracedText text, Tracer t) {
        int n = text.size();
        String s = text.toString();
        List<String> characters = new ArrayList<>();
        List<String> places = new ArrayList<>();
        for (int i = 0; i < n; i++) {
            characters.add(String.valueOf(s.charAt(i)));
            places.add(String.valueOf(i));
        }
        TracedGrid keys = t.table("keys", List.of("rank", "next"), characters);
        TracedGrid order = t.table("sorted", List.of("sa", "lcp"), places);

        // To begin with, a suffix is ranked by its first character alone.
        t.note("Rank every suffix by its first character");
        String letters = s.chars().distinct().sorted()
                .collect(StringBuilder::new, StringBuilder::appendCodePoint, StringBuilder::append).toString();
        for (int i = 0; i < n; i++) {
            keys.set(RANK, i, letters.indexOf(s.charAt(i)));
        }

        boolean[] settled = new boolean[n]; // by place in the order: is the suffix there in its final place?
        int k = 1; // the ranks say how the suffixes compare on their first k characters
        while (true) {
            // The first 2k characters of a suffix are its first k, then the first k of the suffix
            // k places on. A suffix that ends before that gets -1, which sorts before every rank.
            t.note("Sort by the first " + 2 * k + " characters: pair each rank with the rank " + k + " to its right");
            for (int i = 0; i < n; i++) {
                keys.set(NEXT, i, i + k < n ? keys.value(RANK, i + k) : -1);
            }
            List<Integer> byPair = new ArrayList<>();
            for (int i = 0; i < n; i++) {
                byPair.add(i);
            }
            byPair.sort((a, b) -> {
                int byKey = comparePairs(keys, a, b);
                return byKey != 0 ? byKey : Integer.compare(a, b);
            });
            for (int j = 0; j < n; j++) {
                order.set(SA, j, byPair.get(j));
            }

            // Number the pairs in sorted order. Equal pairs are equal first 2k characters: one rank.
            int[] ranks = new int[n]; // by place in the order
            for (int j = 1; j < n; j++) {
                ranks[j] = comparePairs(keys, byPair.get(j), byPair.get(j - 1)) == 0 ? ranks[j - 1] : ranks[j - 1] + 1;
            }
            for (int j = 0; j < n; j++) {
                keys.set(RANK, byPair.get(j), ranks[j]);
                boolean alone = (j == 0 || ranks[j - 1] != ranks[j]) && (j == n - 1 || ranks[j + 1] != ranks[j]);
                if (alone && !settled[j]) {
                    order.mark(SA, j, "done"); // no other suffix shares its rank: it will not move again
                    settled[j] = true;
                }
            }
            if (ranks[n - 1] == n - 1) break; // every suffix has a rank of its own: the order is final
            k *= 2;
        }
        return new Tables(keys, order);
    }

    /** Order two suffixes by their pairs (rank, next). */
    private static int comparePairs(TracedGrid keys, int a, int b) {
        if (keys.value(RANK, a) != keys.value(RANK, b)) {
            return Integer.compare(keys.value(RANK, a), keys.value(RANK, b));
        }
        return Integer.compare(keys.value(NEXT, a), keys.value(NEXT, b));
    }

    /**
     * Kasai's algorithm: fill row {@code lcp}.
     *
     * <p>Entry j is the number of leading characters that the suffix in place j shares with the
     * suffix in place j - 1, its neighbour in sorted order.
     */
    public static void lcpArray(TracedText text, TracedGrid keys, TracedGrid order) {
        int n = text.size();
        order.set(LCP, 0, 0); // the first suffix has none before it
        int shared = 0;
        for (int i = 0; i < n; i++) { // the suffixes in the order of the text: each is the one before with a character removed
            int j = keys.get(RANK, i);
            if (j == 0) {
                shared = 0;
                continue;
            }
            int neighbour = order.get(SA, j - 1);
            text.range("suffix", i, n - 1);
            text.range("neighbour", neighbour, n - 1);
            while (i + shared < n && neighbour + shared < n && text.equal(i + shared, text, neighbour + shared)) {
                shared++;
            }
            order.set(LCP, j, shared);
            if (shared > 0) shared--; // the next suffix keeps all but the first of these characters
        }
        text.range("suffix", 0, -1);
        text.range("neighbour", 0, -1);
    }

    /** The longest substring that occurs at least twice: the largest entry of row {@code lcp}. */
    public static String longestRepeat(TracedText text, TracedGrid order, Tracer t) {
        int best = 0;
        for (int j = 1; j < text.size(); j++) {
            if (order.value(LCP, j) > order.value(LCP, best)) best = j;
        }
        int length = order.value(LCP, best);
        if (length == 0) {
            t.note("Every entry of lcp is 0: no character occurs twice");
            return "";
        }
        int start = order.value(SA, best);
        order.mark(LCP, best, "path");
        text.range("repeat", start, start + length - 1);
        String repeat = text.toString().substring(start, start + length);
        t.note("The largest entry of lcp is " + length + ": \"" + repeat + "\" is the longest substring that occurs twice");
        return repeat;
    }

    /**
     * Compare the suffix that starts at {@code start} with the pattern.
     *
     * <p>Returns -1 if the suffix sorts before the pattern, 0 if it begins with the pattern,
     * and 1 if it sorts after it.
     */
    public static int compare(TracedText text, int start, TracedText pattern) {
        pattern.align(text, start);
        for (int c = 0; c < pattern.size(); c++) {
            if (start + c == text.size()) {
                return -1; // the suffix ran out first: a string sorts before any longer string it begins
            }
            if (!text.equal(start + c, pattern, c)) {
                return text.peek(start + c) < pattern.peek(c) ? -1 : 1;
            }
        }
        return 0;
    }

    /** Every position at which the non-empty pattern occurs in the text, in increasing order. */
    public static List<Integer> findAll(TracedText text, TracedText pattern, TracedGrid order, Tracer t) {
        int n = text.size();
        int m = pattern.size();
        // Binary search for the first suffix that does not sort before the pattern: its place is in lo..hi.
        int lo = 0;
        int hi = n;
        boolean begins = false; // does the suffix in place hi begin with the pattern?
        t.set("lo", lo);
        t.set("hi", hi);
        while (lo < hi) {
            int mid = (lo + hi) / 2;
            int start = order.get(SA, mid);
            int verdict = compare(text, start, pattern);
            if (verdict < 0) {
                lo = mid + 1;
                t.set("lo", lo);
            } else {
                hi = mid;
                begins = verdict == 0;
                t.set("hi", hi);
            }
        }

        // The suffixes that begin with the pattern stand together in the order, and lcp says where they stop.
        List<Integer> found = new ArrayList<>();
        if (begins) {
            int j = lo;
            found.add(order.value(SA, j));
            order.mark(SA, j, "path");
            j++;
            while (j < n && order.get(LCP, j) >= m) {
                found.add(order.value(SA, j));
                order.mark(SA, j, "path");
                j++;
            }
        }
        Collections.sort(found);
        return found;
    }

    public static void run(Json input, Tracer t) {
        TracedText text = t.text("text", input.get("text").asString());
        TracedText pattern = input.has("pattern") ? t.text("pattern", input.get("pattern").asString()) : null;
        Tables tables = suffixArray(text, t);
        lcpArray(text, tables.keys(), tables.order());
        if (pattern != null) {
            List<Integer> found = findAll(text, pattern, tables.order(), t);
            if (!found.isEmpty()) {
                t.set("matches", found.stream().map(String::valueOf).collect(Collectors.joining(", ")));
            } else {
                t.note("The pattern does not occur in the text");
            }
        } else {
            longestRepeat(text, tables.order(), t);
        }
    }
}

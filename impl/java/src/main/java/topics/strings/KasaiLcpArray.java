// Kasai's algorithm: the LCP array of a text from its suffix array in O(n), carrying the shared length from one suffix to the next.
package topics.strings;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class KasaiLcpArray {
    private KasaiLcpArray() {}

    public static final int SA = 0, LCP = 1; // the rows of the table of sorted suffixes: one column for each place in the order

    /** The suffix array, by plain comparison of the suffixes: the input to Kasai's algorithm, not part of it. */
    public static List<Integer> sortedSuffixes(String s) {
        List<Integer> order = new ArrayList<>();
        for (int i = 0; i < s.length(); i++) order.add(i);
        order.sort((a, b) -> s.substring(a).compareTo(s.substring(b)));
        return order;
    }

    /**
     * Fill row {@code lcp} of {@code order}: entry k is how many leading characters the suffix in place k
     * shares with the suffix in place k - 1, its neighbour in sorted order. Entry 0 is 0.
     *
     * <p>The suffixes are taken in the order of the text, so that each is the one before with its first
     * character removed, and the shared length h carries over less one.
     */
    public static List<Integer> lcpArray(TracedText text, TracedGrid order, TracedGrid rank, Tracer t) {
        int n = text.size();
        String s = text.toString();
        TracedText suffix = t.text("suffix", s); // the suffix at i, whose first character is cut off as i moves on
        TracedText neighbour = t.text("neighbour", ""); // the suffix just before it in sorted order
        neighbour.align(suffix, 0);
        order.set(LCP, 0, 0); // the first suffix has nothing before it
        int h = 0;
        t.set("h", h);
        int shown = 0; // how many characters the range "first h" covers
        for (int i = 0; i < n; i++) {
            if (i > 0) {
                suffix.remove(0); // the h - 1 characters still marked are still shared, with the new neighbour too
            }
            text.pointer("i", i);
            int k = rank.get(0, i);
            int j = -1;
            if (k == 0) {
                h = 0; // the smallest suffix has no neighbour (h is already 0: a larger h would put a suffix before it)
                text.pointer("j", j);
                neighbour.clear();
            } else {
                j = order.get(SA, k - 1);
                text.pointer("j", j);
                neighbour.splice(0, neighbour.size(), s.substring(j));
            }
            if (h > 0 || shown > 0) {
                neighbour.range("first h", 0, h - 1); // known to be shared before any comparison
                shown = h;
            }
            if (k == 0) continue;
            while (i + h < n && j + h < n && suffix.equal(h, neighbour, h)) {
                suffix.mark(h, "done");
                h++;
            }
            order.set(LCP, k, h);
            if (h > 0) {
                h--; // the next suffix keeps all but the first of these characters
            }
            t.set("h", h);
        }
        text.pointer("i", -1);
        text.pointer("j", -1);
        if (shown > 0) neighbour.range("first h", 0, -1);
        List<Integer> lcp = new ArrayList<>();
        for (int k = 0; k < n; k++) lcp.add(order.value(LCP, k));
        return lcp;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Shared");
        String s = input.get("text").asString();
        int n = s.length();
        TracedText text = t.text("text", s);
        List<String> places = new ArrayList<>();
        List<String> characters = new ArrayList<>();
        for (int k = 0; k < n; k++) {
            places.add(String.valueOf(k));
            characters.add(String.valueOf(s.charAt(k)));
        }
        TracedGrid order = t.table("sorted", List.of("sa", "lcp"), places);
        TracedGrid rank = t.table("rank", List.of("rank"), characters);

        // The suffix array is given; its inverse, rank, says where each suffix stands in the order.
        t.note("The suffix array lists the suffixes in sorted order; rank is its inverse");
        List<Integer> sa = sortedSuffixes(s);
        for (int k = 0; k < n; k++) {
            order.set(SA, k, sa.get(k));
        }
        for (int k = 0; k < n; k++) {
            int i = order.get(SA, k);
            rank.set(0, i, k);
        }

        List<Integer> lcp = lcpArray(text, order, rank, t);

        // Every substring is the beginning of a suffix; lcp[k] of those beginnings were already counted with the suffix before.
        int total = n * (n + 1) / 2;
        int repeated = 0;
        for (int value : lcp) repeated += value;
        t.set("distinct substrings", total - repeated);
        t.note(total + " substrings counted at every place they start, less the " + repeated
                + " that lcp says the suffix before already began with: " + (total - repeated) + " distinct");
    }
}

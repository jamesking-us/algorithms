// Contamination check: find benchmark items that also appear in a training corpus. Hash every run of
// n consecutive words (n-gram) of the corpus into a set; score each benchmark item by the share of its
// own n-grams found there; flag the items above a threshold; then compare the pass rate on flagged items
// with the rate on the rest. A canary string, an unlikely marker published with the benchmark, is looked
// for as well. The corpus is a handful of invented sentences, and whether an item was passed comes from a
// lookup table that stands in for a model.
package topics.agents;

import algoviz.Json;
import algoviz.TracedBuckets;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ContaminationCheck {
    private ContaminationCheck() {}

    private static final int FNV_OFFSET = (int) 2166136261L;
    private static final int FNV_PRIME = 16777619;
    private static final int NGRAMS = 0, FOUND = 1, SHARE = 2, FLAGGED = 3, PASSED = 4; // the columns of the benchmark table

    /** How many n-grams an item has and how many of them are in the set. */
    public record Overlap(int total, int found) {}

    /** The words of a text, separated by spaces. */
    public static List<String> splitWords(String text) {
        List<String> words = new ArrayList<>();
        int i = 0;
        while (i < text.length()) {
            if (text.charAt(i) == ' ') {
                i++;
                continue;
            }
            int j = i;
            while (j < text.length() && text.charAt(j) != ' ') {
                j++;
            }
            words.add(text.substring(i, j));
            i = j;
        }
        return words;
    }

    /** Words first .. first + n - 1 with a space between each two: the n-gram as it is shown. */
    public static String runOfWords(List<String> words, int first, int n) {
        StringBuilder shown = new StringBuilder(words.get(first));
        for (int k = first + 1; k < first + n; k++) {
            shown.append(' ').append(words.get(k));
        }
        return shown.toString();
    }

    /**
     * The 32-bit FNV-1a hash of words first .. first + n - 1 joined by spaces, less its top bit. An
     * int multiplication keeps the low 32 bits, which is what the hash asks for.
     */
    public static int ngramKey(List<String> words, int first, int n) {
        int h = FNV_OFFSET;
        for (int k = first; k < first + n; k++) {
            if (k > first) {
                h = (h ^ 32) * FNV_PRIME; // the space between two words
            }
            String word = words.get(k);
            for (int c = 0; c < word.length(); c++) {
                h = (h ^ word.charAt(c)) * FNV_PRIME;
            }
        }
        return h & 0x7FFFFFFF;
    }

    /** The last four hexadecimal digits of a key, to show in the table. */
    public static String shortForm(int key) {
        String digits = "0123456789abcdef";
        StringBuilder text = new StringBuilder();
        for (int shift = 12; shift >= 0; shift -= 4) {
            text.append(digits.charAt((key >> shift) & 15));
        }
        return text.toString();
    }

    /** Where the key is in its bucket, or -1. */
    private static int position(TracedBuckets seen, int key) {
        int bucket = key % seen.count();
        for (int i = 0; i < seen.size(bucket); i++) {
            if (seen.peekKey(bucket, i) == key) {
                return i;
            }
        }
        return -1;
    }

    /** Put the hash of every n-gram of every document into the set. Return how many distinct ones. */
    public static int indexCorpus(List<String> corpus, int n, TracedBuckets seen, Tracer t) {
        int stored = 0;
        for (int d = 0; d < corpus.size(); d++) {
            t.set("reading", "corpus document " + (d + 1));
            List<String> words = splitWords(corpus.get(d));
            for (int first = 0; first < words.size() - n + 1; first++) {
                int key = ngramKey(words, first, n);
                if (position(seen, key) < 0) {
                    t.set("n-gram", runOfWords(words, first, n));
                    seen.put(key % seen.count(), key, shortForm(key));
                    stored++;
                }
            }
        }
        return stored;
    }

    /** Slide a window of n words along the item and look each n-gram up. */
    public static Overlap overlap(String text, int n, TracedBuckets seen, Tracer t) {
        List<String> words = splitWords(text);
        int total = words.size() - n + 1;
        int found = 0;
        for (int first = 0; first < total; first++) {
            int key = ngramKey(words, first, n);
            t.set("n-gram", runOfWords(words, first, n));
            seen.probe(key % seen.count());
            int i = position(seen, key);
            if (i >= 0) {
                seen.key(key % seen.count(), i);
                found++;
            }
        }
        return new Overlap(Math.max(total, 0), found);
    }

    /** The number of the first document that contains the canary string as a word, or 0. */
    public static int findCanary(List<String> corpus, String canary) {
        for (int d = 0; d < corpus.size(); d++) {
            for (String word : splitWords(corpus.get(d))) {
                if (word.equals(canary)) {
                    return d + 1;
                }
            }
        }
        return 0;
    }

    /** Score every item and flag those whose share of n-grams found is at least `threshold` percent. */
    private static boolean[] check(Json items, int n, int threshold, TracedBuckets seen, TracedGrid table, Tracer t) {
        boolean[] flagged = new boolean[items.size()];
        for (int i = 0; i < items.size(); i++) {
            t.set("reading", "benchmark item " + (i + 1));
            Overlap o = overlap(items.get(i).get("text").asString(), n, seen, t);
            table.set(i, NGRAMS, o.total());
            table.set(i, FOUND, o.found());
            int share = o.total() > 0 ? 100 * o.found() / o.total() : 0;
            table.set(i, SHARE, share);
            boolean flag = o.total() > 0 && 100 * o.found() >= threshold * o.total();
            if (flag) {
                table.setText(i, FLAGGED, "flag");
                table.mark(i, FLAGGED, "target");
            }
            flagged[i] = flag;
        }
        return flagged;
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "Flagged: overlaps the corpus");
        t.legend("done", "Passed");
        t.legend("frontier", "The check got this item wrong");
        int n = input.get("n").asInt();
        int threshold = input.get("threshold").asInt();
        List<String> corpus = new ArrayList<>();
        for (Json document : input.get("corpus").asList()) {
            corpus.add(document.asString());
        }
        Json items = input.get("items");
        int count = items.size();
        t.set("n", n);
        TracedBuckets seen = t.buckets("corpus n-grams", input.get("buckets").asInt());
        int stored = indexCorpus(corpus, n, seen, t);
        t.note("The corpus of " + corpus.size() + " documents has " + stored + " distinct runs of " + n
                + " words. Only their hashes are kept: four digits of each are shown");
        List<String> rows = new ArrayList<>();
        for (int i = 0; i < count; i++) {
            rows.add("item " + (i + 1) + ", " + items.get(i).get("origin").asString());
        }
        TracedGrid table = t.table("benchmark", rows, List.of("n-grams", "found", "share %", "flagged", "passed"));
        boolean[] flagged = check(items, n, threshold, seen, table, t);

        // The stand-in's results on the items the check flagged and on the ones it calls clean.
        int flaggedCount = 0;
        int flaggedPassed = 0;
        int cleanPassed = 0;
        int missed = 0;
        int falseFlags = 0;
        for (int i = 0; i < count; i++) {
            boolean passed = items.get(i).get("passed").asInt() == 1;
            boolean isNew = items.get(i).get("origin").asString().equals("new");
            table.setText(i, PASSED, passed ? "yes" : "no");
            if (passed) {
                table.mark(i, PASSED, "done");
            }
            if (flagged[i]) {
                flaggedCount++;
                flaggedPassed += passed ? 1 : 0;
            } else {
                cleanPassed += passed ? 1 : 0;
            }
            if (flagged[i] && isNew) {
                falseFlags++;
                table.mark(i, FLAGGED, "frontier");
            }
            if (!flagged[i] && !isNew) {
                missed++;
                table.setText(i, FLAGGED, "miss");
                table.mark(i, FLAGGED, "frontier");
            }
        }
        int cleanCount = count - flaggedCount;
        t.set("passed, flagged items", flaggedPassed + " of " + flaggedCount);
        t.set("passed, other items", cleanPassed + " of " + cleanCount);
        t.set("leaked items missed", missed);
        t.set("new items flagged", falseFlags);
        String canary = input.get("canary").asString();
        if (!canary.isEmpty()) {
            int document = findCanary(corpus, canary);
            t.set("canary string", document > 0 ? "in document " + document : "not in the corpus");
            if (document > 0) {
                t.note("The benchmark's canary string " + canary + " is in document " + document
                        + ": the benchmark file itself was collected, whatever the overlap scores say");
            }
        }
        if (flaggedCount == 0) {
            t.note("No item shares " + threshold + "% of its " + n + "-word runs with the corpus. The stand-in passes "
                    + cleanPassed + " of " + cleanCount + " items");
        } else {
            t.note("Flagged items: the stand-in passes " + flaggedPassed + " of " + flaggedCount + ". Other items: "
                    + cleanPassed + " of " + cleanCount
                    + ". The second figure is the one to report, as far as the check can be trusted");
        }
    }
}

// SimHash: a short fingerprint of a document in which similar documents get fingerprints that
// differ in few bits. Every word votes on every bit, by its hash and its weight, and the sign of
// each total is the bit.
package topics.hashing;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Fingerprints of several documents. Each has two rows in the table: the running total
 * for every bit, and the fingerprint read off from the signs. Column c is bit bits - 1 - c,
 * so a row reads like the binary number.
 */
public final class Simhash {
    private static final String NAMES = "ABCDEFGH";

    private final Tracer t;
    private final int bits;
    private final List<TracedText> texts = new ArrayList<>();
    private final TracedGrid table;

    /** A word of a document, where it first appears, and how often it appears: its weight. */
    record Feature(String word, int start, int weight) {}

    public Simhash(Tracer t, List<String> documents, int bits) {
        this.t = t;
        this.bits = bits;
        for (int d = 0; d < documents.size(); d++) {
            texts.add(t.text("document " + NAMES.charAt(d), documents.get(d)));
        }
        List<String> rows = new ArrayList<>();
        for (int d = 0; d < documents.size(); d++) {
            rows.add(NAMES.charAt(d) + " totals");
            rows.add(String.valueOf(NAMES.charAt(d)));
        }
        List<String> columns = new ArrayList<>();
        for (int bit = bits - 1; bit >= 0; bit--) {
            columns.add(String.valueOf(bit));
        }
        this.table = t.table("bits", rows, columns);
        t.legend("rejected", "Differ");
    }

    /** A number computed from every letter of the word. */
    static long hashOf(String word) {
        long h = 0;
        for (int k = 0; k < word.length(); k++) {
            h = (h * 31 + word.charAt(k)) & 0x7FFFFFFFL; // keep 31 bits: the same in every language
        }
        return h;
    }

    /** The word's hash cut to {@code bits} bits: the top bits after multiplying by a constant to mix the letters. */
    static int wordHash(String word, int bits) {
        long mixed = hashOf(word) * 2654435761L % 4294967296L;
        return (int) (mixed >> (32 - bits));
    }

    /** x written in {@code width} binary digits. */
    static String binary(int x, int width) {
        StringBuilder digits = new StringBuilder();
        for (int k = width - 1; k >= 0; k--) {
            digits.append(((x >> k) & 1) == 1 ? '1' : '0');
        }
        return digits.toString();
    }

    /** Each different word of the document, in order of first appearance. */
    static List<Feature> features(String document) {
        List<Feature> found = new ArrayList<>();
        int start = 0;
        for (String word : document.split(" ", -1)) {
            if (!word.isEmpty()) {
                boolean seen = false;
                for (int k = 0; k < found.size(); k++) {
                    Feature feature = found.get(k);
                    if (feature.word().equals(word)) {
                        found.set(k, new Feature(word, feature.start(), feature.weight() + 1));
                        seen = true;
                    }
                }
                if (!seen) {
                    found.add(new Feature(word, start, 1));
                }
            }
            start += word.length() + 1;
        }
        return found;
    }

    /** Add up the words' votes on every bit, then keep the bits whose total is positive. */
    public int fingerprint(int d) {
        TracedText text = texts.get(d);
        int totals = 2 * d;
        boolean first = true;
        for (Feature feature : features(text.toString())) {
            text.range("word", feature.start(), feature.start() + feature.word().length() - 1);
            int h = wordHash(feature.word(), bits);
            t.set("hash", feature.word() + ": " + binary(h, bits) + ", weight " + feature.weight());
            for (int c = 0; c < bits; c++) {
                int vote = ((h >> (bits - 1 - c)) & 1) == 1 ? feature.weight() : -feature.weight();
                if (first) {
                    table.set(totals, c, vote);
                } else {
                    table.set(totals, c, table.value(totals, c) + vote);
                }
            }
            first = false;
        }
        text.range("word", 1, 0);
        t.set("hash", null);
        int fingerprint = 0;
        for (int c = 0; c < bits; c++) {
            int bit = table.value(totals, c) > 0 ? 1 : 0;
            table.set(totals + 1, c, bit);
            fingerprint = fingerprint * 2 + bit;
        }
        t.set(String.valueOf(NAMES.charAt(d)), binary(fingerprint, bits));
        return fingerprint;
    }

    /** The Hamming distance: in how many bits the two fingerprints differ. Marks those bits. */
    public int distance(int first, int second) {
        int differ = 0;
        for (int c = 0; c < bits; c++) {
            int a = table.get(2 * first + 1, c);
            int b = table.get(2 * second + 1, c);
            if (a != b) {
                table.mark(2 * first + 1, c, "rejected");
                table.mark(2 * second + 1, c, "rejected");
                differ++;
            }
        }
        return differ;
    }

    public void clearMarks(int first, int second) {
        for (int c = 0; c < bits; c++) {
            if (table.value(2 * first + 1, c) != table.value(2 * second + 1, c)) {
                table.mark(2 * first + 1, c, "idle");
                table.mark(2 * second + 1, c, "idle");
            }
        }
    }

    public static void run(Json input, Tracer t) {
        List<String> documents = new ArrayList<>();
        for (Json document : input.get("documents").asList()) {
            documents.add(document.asString());
        }
        int bits = input.get("bits").asInt();
        Simhash simhash = new Simhash(t, documents, bits);
        for (int d = 0; d < documents.size(); d++) {
            simhash.fingerprint(d);
        }
        int[] previous = null;
        for (int first = 0; first < documents.size(); first++) {
            for (int second = first + 1; second < documents.size(); second++) {
                if (previous != null) {
                    simhash.clearMarks(previous[0], previous[1]);
                }
                int differ = simhash.distance(first, second);
                String pair = NAMES.charAt(first) + " and " + NAMES.charAt(second);
                t.set(pair, differ + " of " + bits + " bits differ");
                t.note(pair + ": the fingerprints differ in " + differ + " of " + bits + " bits");
                previous = new int[] {first, second};
            }
        }
    }
}

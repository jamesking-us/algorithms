// MinHash: estimate how alike two documents are from a short signature of each. For every
// hash function a signature keeps the smallest hash of the document's shingles, and two
// documents agree on it with probability equal to their Jaccard similarity.
package topics.hashing;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/** Signatures of several documents: column d of the table is the signature of document d. */
public final class Minhash {
    /** Hash values run from 0 to 1008. */
    public static final long PRIME = 1009;
    private static final String NAMES = "ABCDEFGH";

    private final Tracer t;
    private final int width;
    private final int hashes;
    private final List<TracedText> texts = new ArrayList<>();
    private final TracedGrid signatures;

    public Minhash(Tracer t, List<String> documents, int width, int hashes) {
        this.t = t;
        this.width = width;
        this.hashes = hashes;
        for (int d = 0; d < documents.size(); d++) {
            texts.add(t.text("document " + NAMES.charAt(d), documents.get(d)));
        }
        List<String> rows = new ArrayList<>();
        for (int row = 0; row < hashes; row++) {
            rows.add("h" + (row + 1));
        }
        List<String> columns = new ArrayList<>();
        for (int d = 0; d < documents.size(); d++) {
            columns.add(String.valueOf(NAMES.charAt(d)));
        }
        this.signatures = t.table("signatures", rows, columns);
        t.legend("done", "Agree");
        t.legend("rejected", "Differ");
    }

    /** A distinct number for every shingle: its characters as digits in base 128. */
    static long shingleCode(String text) {
        long code = 0;
        for (int k = 0; k < text.length(); k++) {
            code = code * 128 + text.charAt(k);
        }
        return code;
    }

    /** Hash function number {@code row}: (a * code + b) mod 1009, with a and b fixed by a formula. */
    static int hashValue(int row, long code) {
        long a = 211L * (row + 1) % PRIME;
        long b = (97L * (row + 1) + 13) % PRIME;
        return (int) ((a * code + b) % PRIME);
    }

    /** Every run of {@code width} consecutive characters, each once, in order of first appearance. */
    static List<String> shingleSet(String text, int width) {
        List<String> found = new ArrayList<>();
        for (int start = 0; start + width <= text.length(); start++) {
            String shingle = text.substring(start, start + width);
            if (!found.contains(shingle)) {
                found.add(shingle);
            }
        }
        return found;
    }

    /** The exact Jaccard similarity of two documents' shingle sets, as {shared, together}. */
    static int[] jaccard(String first, String second, int width) {
        List<String> a = shingleSet(first, width);
        List<String> b = shingleSet(second, width);
        int shared = 0;
        for (String shingle : a) {
            if (b.contains(shingle)) {
                shared++;
            }
        }
        return new int[] {shared, a.size() + b.size() - shared};
    }

    /** numerator / denominator as a whole percentage, rounded half up, in integer arithmetic. */
    static int percent(int numerator, int denominator) {
        return (200 * numerator + denominator) / (2 * denominator);
    }

    /** Fill column d: for each hash function, the smallest hash over the document's shingles. */
    public void sign(int d) {
        TracedText text = texts.get(d);
        for (int start = 0; start < text.size() - width + 1; start++) {
            text.range("shingle", start, start + width - 1);
            String shingle = text.toString().substring(start, start + width);
            int[] values = new int[hashes];
            StringBuilder shown = new StringBuilder("\"" + shingle + "\": ");
            for (int row = 0; row < hashes; row++) {
                values[row] = hashValue(row, shingleCode(shingle));
                shown.append(row > 0 ? ", " : "").append(values[row]);
            }
            t.set("hashes", shown.toString());
            for (int row = 0; row < hashes; row++) {
                if (start == 0) {
                    signatures.set(row, d, values[row]);
                } else if (values[row] < signatures.get(row, d)) {
                    signatures.set(row, d, values[row]);
                }
            }
        }
        text.range("shingle", 1, 0);
    }

    /** In how many rows the two signatures agree. Marks each pair of cells. */
    public int compare(int first, int second) {
        int agree = 0;
        for (int row = 0; row < hashes; row++) {
            int left = signatures.get(row, first);
            int right = signatures.get(row, second);
            String state = left == right ? "done" : "rejected";
            signatures.mark(row, first, state);
            signatures.mark(row, second, state);
            if (left == right) {
                agree++;
            }
        }
        return agree;
    }

    public void clearMarks(int first, int second) {
        for (int row = 0; row < hashes; row++) {
            signatures.mark(row, first, "idle");
            signatures.mark(row, second, "idle");
        }
    }

    public static void run(Json input, Tracer t) {
        List<String> documents = new ArrayList<>();
        for (Json document : input.get("documents").asList()) {
            documents.add(document.asString());
        }
        int width = input.get("shingle").asInt();
        int hashes = input.get("hashes").asInt();
        Minhash minhash = new Minhash(t, documents, width, hashes);
        for (int d = 0; d < documents.size(); d++) {
            minhash.sign(d);
        }
        int[] previous = null;
        for (int first = 0; first < documents.size(); first++) {
            for (int second = first + 1; second < documents.size(); second++) {
                if (previous != null) {
                    minhash.clearMarks(previous[0], previous[1]);
                }
                int agree = minhash.compare(first, second);
                int[] truth = jaccard(documents.get(first), documents.get(second), width);
                String pair = NAMES.charAt(first) + " and " + NAMES.charAt(second);
                String estimate = agree + "/" + hashes + " = " + percent(agree, hashes) + "%";
                String exact = truth[0] + "/" + truth[1] + " = " + percent(truth[0], truth[1]) + "%";
                t.set(pair, "estimate " + estimate + ", true " + exact);
                t.note(pair + ": the signatures agree in " + estimate + " of rows; the shingle sets share " + exact);
                previous = new int[] {first, second};
            }
        }
    }
}

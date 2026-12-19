// Compressed posting lists: the sorted ids of the documents that contain a word, stored as the
// gaps between them, and those gaps written with variable-byte or Elias-gamma codes. Two lists are
// intersected by merging, or by galloping through the long one when the other is short. Last, the
// first list is split into blocks of 2^b ids and each block stored the cheaper way, as a sorted
// array of offsets or as a bitmap, as Roaring bitmaps do.
package topics.searching;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class CompressedPostingLists {
    private CompressedPostingLists() {}

    private static final int ID = 0, GAP = 1, VBYTE = 2, GAMMA = 3; // the rows of a posting list's table
    private static final int KIND = 0, BITS = 1; // the first columns of the containers table; offsets or bitmap bits follow
    private static final int WINDOW = 24; // the stream shows only its last bits, so that a long list stays readable

    /** Variable-byte: seven bits of the number per byte, the eighth says whether another byte follows. */
    public static int vbyteBits(int gap) {
        int size = 8;
        while (gap >= 128) {
            gap /= 128;
            size += 8;
        }
        return size;
    }

    /** Elias gamma: the number in binary, after as many 0s as it has digits after the first. */
    public static String gammaCode(int gap) {
        StringBuilder digits = new StringBuilder();
        while (gap > 0) {
            digits.insert(0, gap % 2);
            gap /= 2;
        }
        return "0".repeat(digits.length() - 1) + digits;
    }

    /** A table with the ids in its first row; the gaps and their code sizes are filled in by encode. */
    public static TracedGrid postingTable(String word, int[] ids, Tracer t) {
        StringBuilder first = new StringBuilder();
        StringBuilder empty = new StringBuilder();
        StringBuilder columns = new StringBuilder();
        for (int i = 0; i < ids.length; i++) {
            String comma = i > 0 ? ", " : "";
            first.append(comma).append(ids[i]);
            empty.append(comma).append("null");
            columns.append(comma).append('"').append(i).append('"');
        }
        String row = "[" + empty + "]";
        return t.grid(word, Json.parse("{\"values\": [[" + first + "], " + row + ", " + row + ", " + row + "], "
                + "\"row_labels\": [\"id\", \"gap\", \"vbyte bits\", \"gamma bits\"], \"col_labels\": [" + columns + "]}"));
    }

    /** Write each id as its gap from the one before, and size the gap in both codes. */
    public static void encode(String word, TracedGrid table, TracedText stream, Tracer t) {
        stream.clear();
        int previous = 0;
        int vbyte = 0;
        int gamma = 0;
        for (int i = 0; i < table.cols(); i++) {
            int doc = table.get(ID, i);
            int gap = doc - previous;
            previous = doc;
            table.set(GAP, i, gap);
            table.set(VBYTE, i, vbyteBits(gap));
            String code = gammaCode(gap);
            table.set(GAMMA, i, code.length());
            int overflow = Math.min(stream.size(), stream.size() + code.length() - WINDOW);
            if (overflow > 0) stream.remove(0, overflow); // the oldest bits scroll off the front
            stream.append(code);
            vbyte += vbyteBits(gap);
            gamma += code.length();
        }
        t.note(word + ": " + table.cols() + " ids take " + (32 * table.cols()) + " bits as 32-bit numbers, " + vbyte
                + " as variable bytes, " + gamma + " in Elias gamma");
    }

    /** Walk both lists together, always advancing the one with the smaller id. */
    public static List<Integer> merge(TracedGrid a, TracedGrid b, Tracer t) {
        List<Integer> found = new ArrayList<>();
        int comparisons = 0;
        int i = 0;
        int j = 0;
        while (i < a.cols() && j < b.cols()) {
            int x = a.get(ID, i);
            int y = b.get(ID, j);
            comparisons++;
            t.set("comparisons", comparisons);
            if (x == y) {
                a.mark(ID, i, "target");
                b.mark(ID, j, "target");
                found.add(x);
                i++;
                j++;
            } else if (x < y) {
                i++;
            } else {
                j++;
            }
        }
        t.note("Merging: " + comparisons + " comparisons, at most one per id of the two lists");
        return found;
    }

    /** For each id of the short list, look ahead in the long one 1, 2, 4, 8 ... places, then binary search. */
    public static List<Integer> gallop(TracedGrid longList, TracedGrid shortList, Tracer t) {
        List<Integer> found = new ArrayList<>();
        int probes = 0;
        int lo = 0; // everything in the long list before lo is smaller than the ids still to find
        int n = longList.cols();
        for (int j = 0; j < shortList.cols(); j++) {
            int y = shortList.get(ID, j);
            int below = lo - 1; // the last position known to hold an id smaller than y
            int step = 1;
            int high = n; // the first position known to hold an id of at least y, or n
            while (lo + step - 1 < n) {
                int probe = lo + step - 1;
                probes++;
                longList.mark(ID, probe, "visited");
                if (longList.get(ID, probe) >= y) {
                    high = probe;
                    break;
                }
                below = probe;
                step *= 2;
            }
            int left = below + 1;
            int right = high;
            while (left < right) {
                int middle = (left + right) / 2;
                probes++;
                longList.mark(ID, middle, "visited");
                if (longList.get(ID, middle) >= y) {
                    right = middle;
                } else {
                    left = middle + 1;
                }
            }
            t.set("probes", probes);
            if (left < n && longList.value(ID, left) == y) {
                longList.mark(ID, left, "target");
                found.add(y);
                lo = left + 1;
            } else {
                lo = left;
            }
        }
        t.note("Galloping: " + probes + " probes of the long list");
        return found;
    }

    /** Split the ids into blocks of 2^b and store each block as an array of offsets or as a bitmap. */
    public static void containers(String word, TracedGrid table, int blockBits, Tracer t) {
        int size = 1 << blockBits;
        List<String> columns = new ArrayList<>(List.of("kind", "bits"));
        for (int offset = 0; offset < size; offset++) columns.add(String.valueOf(offset));
        TracedGrid store = t.table(word + " containers", List.of(), columns);
        int total = 0;
        int i = 0;
        while (i < table.cols()) {
            int block = table.value(ID, i) / size;
            List<Integer> members = new ArrayList<>();
            while (i < table.cols() && table.value(ID, i) / size == block) {
                members.add(table.value(ID, i) % size);
                i++;
            }
            int row = store.addRow((block * size) + "-" + (block * size + size - 1));
            // An array costs b bits per id, a bitmap one bit per possible id: take the smaller.
            if (members.size() * blockBits <= size) {
                store.setText(row, KIND, "array");
                store.set(row, BITS, members.size() * blockBits);
                for (int k = 0; k < members.size(); k++) store.set(row, BITS + 1 + k, members.get(k));
                total += members.size() * blockBits;
            } else {
                store.setText(row, KIND, "bitmap");
                store.set(row, BITS, size);
                for (int offset : members) store.set(row, BITS + 1 + offset, 1);
                total += size;
            }
        }
        t.note(store.rows() + " containers hold the " + table.cols() + " ids of " + word + " in " + total + " bits");
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "In both");
        t.legend("visited", "Probed");
        Json first = input.get("lists").get(0);
        Json second = input.get("lists").get(1);
        String firstWord = first.get("word").asString();
        String secondWord = second.get("word").asString();
        TracedGrid a = postingTable(firstWord, first.get("ids").asIntArray(), t);
        TracedGrid b = postingTable(secondWord, second.get("ids").asIntArray(), t);
        TracedText stream = t.text("gamma stream", "");
        encode(firstWord, a, stream, t);
        encode(secondWord, b, stream, t);
        List<Integer> found = merge(a, b, t);
        TracedGrid longList = a.cols() >= b.cols() ? a : b;
        TracedGrid shortList = a.cols() >= b.cols() ? b : a;
        List<Integer> again = gallop(longList, shortList, t);
        if (!again.equals(found)) throw new IllegalStateException("galloping and merging disagree");
        List<String> shown = new ArrayList<>();
        for (int doc : found) shown.add(String.valueOf(doc));
        t.set("in both", found.isEmpty() ? "none" : String.join(", ", shown));
        containers(firstWord, a, input.get("block_bits").asInt(), t);
    }
}

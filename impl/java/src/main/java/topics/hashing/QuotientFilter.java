// A quotient filter: a compact table of hash fingerprints that answers "was this word added?"
// with "definitely not" or "probably yes". Each fingerprint is split into a quotient, which picks
// a slot, and a remainder, which is stored; three bits per slot say where each remainder belongs.
package topics.hashing;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * A set of words kept as fingerprints of q + r bits in 2^q slots.
 *
 * <p>The top q bits of a fingerprint, its quotient, name its home slot; the slot stores only
 * the low r bits, its remainder. Remainders with the same quotient sit together in a run, runs
 * sit in order of quotient, and a run is pushed right when the slots it wants are taken. In each
 * slot, {@code occupied} says some fingerprint has this slot as its home, {@code continuation} that
 * the remainder here is not the first of its run, and {@code shifted} that it is not in its home slot.
 */
public final class QuotientFilter {
    private static final int OCCUPIED = 0; // the rows of the table
    private static final int CONTINUATION = 1;
    private static final int SHIFTED = 2;
    private static final int REMAINDER = 3;

    private final Tracer t;
    private final int q;
    private final int r;
    private final int size;
    private final TracedGrid slots;
    private int count = 0;
    private final List<Integer> marked = new ArrayList<>(); // cells the last operation marked, as row * size + slot
    private boolean walked = false; // whether the last operation showed where a cluster and a run start

    public QuotientFilter(Tracer t, int quotientBits, int remainderBits) {
        this.t = t;
        this.q = quotientBits;
        this.r = remainderBits;
        this.size = 1 << quotientBits;
        List<String> columns = new ArrayList<>();
        for (int slot = 0; slot < size; slot++) {
            columns.add(String.valueOf(slot));
        }
        this.slots = t.table("slots", List.of("occupied", "continuation", "shifted", "remainder"), columns);
        t.legend("target", "Home slot");
        t.legend("path", "Run");
        t.legend("done", "Match");
    }

    /** A number computed from every letter of the word. */
    static long hashOf(String word) {
        long h = 0;
        for (int k = 0; k < word.length(); k++) {
            h = (h * 31 + word.charAt(k)) & 0x7FFFFFFFL; // keep 31 bits: the same in every language
        }
        return h;
    }

    /** The top {@code bits} bits of the word's hash, multiplied by a constant to mix the letters together. */
    static int fingerprintOf(String word, int bits) {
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

    /** The word's quotient and remainder, shown in binary. */
    public int[] split(String word) {
        int fingerprint = fingerprintOf(word, q + r);
        int quotient = fingerprint >> r;
        int remainder = fingerprint & ((1 << r) - 1);
        t.set("fingerprint", word + ": " + binary(quotient, q) + " " + binary(remainder, r) + ", quotient " + quotient
                + ", remainder " + remainder);
        return new int[] {quotient, remainder};
    }

    private boolean bit(int row, int slot) {
        return slots.get(row, slot) == 1;
    }

    /** Set or clear one bit, writing only if it changes. A clear bit is shown empty. */
    private void writeBit(int row, int slot, boolean on) {
        if (on && slots.value(row, slot) == 0) {
            slots.set(row, slot, 1);
        } else if (!on && slots.value(row, slot) == 1) {
            slots.clear(row, slot);
        }
    }

    /** A slot holds no remainder exactly when all three of its bits are clear. */
    private boolean isEmpty(int slot) {
        return !bit(OCCUPIED, slot) && !bit(CONTINUATION, slot) && !bit(SHIFTED, slot);
    }

    private int next(int slot) {
        return (slot + 1) % size;
    }

    /**
     * The slot where the run of {@code quotient} starts, or would start. Its occupied bit must be set.
     *
     * <p>Walk back to the start of the cluster, the nearest slot whose remainder is not shifted.
     * From there, runs come in order of quotient: skip one run for each occupied slot passed
     * on the way forward to the home slot.
     */
    private int runStart(int quotient) {
        int b = quotient;
        while (bit(SHIFTED, b)) {
            b = (b + size - 1) % size;
        }
        t.set("cluster start", b);
        int s = b;
        while (b != quotient) {
            s = next(s); // skip the rest of the run that starts at s
            while (bit(CONTINUATION, s)) {
                s = next(s);
            }
            b = next(b); // and go on to the next home slot that has a run
            while (!bit(OCCUPIED, b)) {
                b = next(b);
            }
        }
        t.set("run start", s);
        walked = true;
        return s;
    }

    /** False means the word was never added. True means it probably was. */
    public boolean mightContain(String word) {
        clearMarks();
        int[] parts = split(word);
        int quotient = parts[0];
        int remainder = parts[1];
        mark(OCCUPIED, quotient, "target");
        if (!bit(OCCUPIED, quotient)) {
            t.note(word + ": definitely not added, because no fingerprint has slot " + quotient + " as its home");
            return false;
        }
        int s = runStart(quotient);
        while (true) {
            mark(REMAINDER, s, "path");
            if (slots.get(REMAINDER, s) == remainder) {
                mark(REMAINDER, s, "done");
                t.note(word + ": probably added, because its run holds remainder " + remainder);
                return true;
            }
            s = next(s);
            if (!bit(CONTINUATION, s)) {
                break;
            }
        }
        t.note(word + ": definitely not added, because its run has no remainder " + remainder);
        return false;
    }

    /** Store the word's fingerprint. Returns false if it is already there or no slot is free. */
    public boolean add(String word) {
        clearMarks();
        int[] parts = split(word);
        int quotient = parts[0];
        int remainder = parts[1];
        mark(OCCUPIED, quotient, "target");
        if (count == size) {
            t.note("Every slot is taken: the filter is full");
            return false;
        }
        if (isEmpty(quotient)) {
            slots.set(REMAINDER, quotient, remainder);
            writeBit(OCCUPIED, quotient, true);
            count++;
            t.note("Slot " + quotient + " is empty: the remainder goes straight into its home");
            return true;
        }
        boolean hasRun = bit(OCCUPIED, quotient);
        writeBit(OCCUPIED, quotient, true); // set first, so the walk below stops at this slot
        int s = runStart(quotient);
        if (hasRun) {
            t.note("Slot " + quotient + " already has a run, starting at slot " + s + ": the remainder joins its end");
            // Look along the run for the remainder, and add it after the run's last remainder.
            while (true) {
                mark(REMAINDER, s, "path");
                if (slots.get(REMAINDER, s) == remainder) {
                    t.note("Remainder " + remainder + " is already in the run: nothing to add");
                    return false;
                }
                s = next(s);
                if (!bit(CONTINUATION, s)) {
                    break;
                }
            }
        } else {
            t.note("Slot " + quotient + " gets a new run, at slot " + s + ": after the runs of the home slots before it");
        }
        insertAt(s, remainder, hasRun, s != quotient);
        count++;
        return true;
    }

    /** Put a remainder in slot s, first moving everything from s up to the next empty slot one to the right. */
    private void insertAt(int s, int remainder, boolean continuation, boolean shifted) {
        int e = s;
        while (!isEmpty(e)) {
            e = next(e);
        }
        int last = (e + size - 1) % size;
        if (last == s) {
            t.note("Make room: move the remainder in slot " + s + " one slot right");
        } else if (e != s) {
            t.note("Make room: move the remainders in slots " + s + " to " + last + " one slot right");
        }
        int j = e;
        while (j != s) {
            int i = (j + size - 1) % size;
            int moved = slots.get(REMAINDER, i);
            slots.set(REMAINDER, j, moved);
            writeBit(CONTINUATION, j, slots.value(CONTINUATION, i) == 1);
            writeBit(SHIFTED, j, true); // one slot further from its home than before
            j = i;
        }
        slots.set(REMAINDER, s, remainder);
        writeBit(CONTINUATION, s, continuation);
        writeBit(SHIFTED, s, shifted);
    }

    private void mark(int row, int slot, String state) {
        slots.mark(row, slot, state);
        int cell = row * size + slot;
        if (!marked.contains(cell)) {
            marked.add(cell);
        }
    }

    /** Clear what the last operation marked and showed. */
    private void clearMarks() {
        for (int cell : marked) {
            slots.mark(cell / size, cell % size, "idle");
        }
        marked.clear();
        if (walked) {
            t.set("cluster start", null);
            t.set("run start", null);
            walked = false;
        }
    }

    public static void run(Json input, Tracer t) {
        int quotientBits = input.get("quotient_bits").asInt();
        int remainderBits = input.get("remainder_bits").asInt();
        QuotientFilter words = new QuotientFilter(t, quotientBits, remainderBits);
        List<String> added = new ArrayList<>();
        int width = quotientBits + remainderBits;
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            String word = operation.get(1).asString();
            if (name.equals("add")) {
                words.add(word);
                added.add(word);
            } else if (name.equals("query") && words.mightContain(word) && !added.contains(word)) {
                for (String other : added) {
                    if (fingerprintOf(other, width) == fingerprintOf(word, width)) {
                        t.note("A false positive: " + word + " was never added, but " + other + " has the same fingerprint");
                        break;
                    }
                }
            }
        }
    }
}

// Library sort (gapped insertion sort): keep gaps between the shelved values, so an insertion rarely has to shift far.
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class LibrarySort {
    private LibrarySort() {}

    /**
     * Sort a, using a one-row shelf of 2n slots. After 1, 2, 4, 8, ... insertions the shelved values are
     * spread out again with a gap before each, so that later insertions find room nearby.
     */
    public static void sort(TracedArray a, TracedGrid shelf, Tracer t) {
        int n = a.size();
        boolean[] full = new boolean[shelf.cols()]; // which slots of the shelf hold a value
        int end = 0; // slots from `end` on are all empty
        int shifts = 0; // values moved one slot right to make room
        for (int i = 0; i < n; i++) {
            if (i > 0 && (i & (i - 1)) == 0) {
                end = rebalance(shelf, t, full, i);
            }
            a.pointer("next", i);
            int x = a.get(i);
            t.set("inserting", x);
            int slot = search(shelf, t, full, end, x);
            int moved = place(shelf, full, slot, x);
            if (moved > 0) {
                shifts += moved;
                t.set("shifts", shifts);
            }
            end = Math.max(end, slot + 1);
            while (end < shelf.cols() && full[end]) {
                end++;
            }
            a.mark(i, "visited");
        }
        a.pointer("next", -1);
        t.set("inserting", null);
        // Take the values off the shelf in order, skipping the gaps.
        t.note("Take the values off the shelf from left to right, skipping the gaps");
        int k = 0;
        for (int s = 0; s < shelf.cols(); s++) {
            if (full[s]) {
                int value = shelf.get(0, s);
                a.set(k, value);
                a.mark(k, "done");
                k++;
            }
        }
    }

    /**
     * Spread the `count` shelved values over the first 2 * count slots: value r goes to slot 2r + 1.
     *
     * <p>No value ever sits to the right of its new slot, so moving them from the right end leftwards never
     * overwrites a value that has not moved yet. Returns the new end of the used part.
     */
    private static int rebalance(TracedGrid shelf, Tracer t, boolean[] full, int count) {
        t.note("Shelved so far: " + count + ". Spread the shelf out, with a gap before each value");
        List<Integer> slots = new ArrayList<>();
        for (int s = 0; s < full.length; s++) {
            if (full[s]) {
                slots.add(s);
            }
        }
        for (int r = count - 1; r >= 0; r--) {
            int oldSlot = slots.get(r);
            int newSlot = 2 * r + 1;
            if (oldSlot != newSlot) {
                int value = shelf.get(0, oldSlot);
                shelf.clear(0, oldSlot);
                full[oldSlot] = false;
                shelf.set(0, newSlot, value);
                full[newSlot] = true;
            }
        }
        return 2 * count;
    }

    /**
     * Binary search the gapped shelf[0..end-1] for the slot that x goes in, after any equal values.
     *
     * <p>Every value left of `lo` is at most x and every value from `hi` on is larger. A probe that lands in a
     * gap walks right to the nearest value; if there is none before `hi`, the gaps can all be skipped.
     */
    private static int search(TracedGrid shelf, Tracer t, boolean[] full, int end, int x) {
        int lo = 0;
        int hi = end;
        while (lo < hi) {
            t.set("search", "slots " + lo + " to " + (hi - 1));
            int mid = lo + (hi - lo) / 2;
            int probe = mid;
            while (probe < hi && !full[probe]) {
                shelf.get(0, probe); // an empty slot: look one further right
                probe++;
            }
            if (probe == hi) {
                hi = mid; // only gaps from mid to hi
            } else if (shelf.get(0, probe) <= x) {
                lo = probe + 1;
            } else {
                hi = mid;
            }
        }
        t.set("search", null);
        return lo;
    }

    /**
     * Put x into the gap at `slot`, or just before it; if both are taken, shift the run that starts at
     * `slot` one place right, into the first gap after it. Returns the number of values shifted.
     */
    private static int place(TracedGrid shelf, boolean[] full, int slot, int x) {
        if (!full[slot]) {
            shelf.set(0, slot, x);
            full[slot] = true;
            return 0;
        }
        if (slot > 0 && !full[slot - 1]) {
            shelf.set(0, slot - 1, x);
            full[slot - 1] = true;
            return 0;
        }
        int gap = slot;
        while (full[gap]) {
            gap++;
        }
        for (int s = gap; s > slot; s--) {
            int moved = shelf.get(0, s - 1);
            shelf.set(0, s, moved);
        }
        full[gap] = true;
        shelf.set(0, slot, x);
        return gap - slot;
    }

    public static void run(Json input, Tracer t) {
        TracedArray a = t.array("a", input.get("values"));
        List<String> slots = new ArrayList<>();
        for (int s = 0; s < 2 * a.size(); s++) {
            slots.add(Integer.toString(s));
        }
        sort(a, t.table("shelf", List.of("shelf"), slots), t);
    }
}

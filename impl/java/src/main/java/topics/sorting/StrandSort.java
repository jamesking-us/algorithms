// Strand sort: pull an increasing strand out of the input, merge it into the output, and repeat.
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class StrandSort {
    private StrandSort() {}

    /** Sort a. Values not yet pulled stay packed at the front of a; the sorted output grows at its back. */
    public static void sort(TracedArray a, Tracer t) {
        int n = a.size();
        TracedArray strand = t.array("strand", new int[n]);
        strand.extent(0, n);
        int remaining = n; // a[0..remaining-1] is still unsorted
        int sortedFrom = n; // a[sortedFrom..n-1] is sorted
        int strands = 0;
        t.note("Pull an increasing strand out of the unsorted front of a, then merge it into the sorted back");
        while (remaining > 0) {
            strands++;
            t.set("strands", strands);
            int length = pullStrand(a, strand, remaining);
            remaining -= length;
            merge(a, strand, length, sortedFrom);
            sortedFrom -= length;
        }
        for (int i = 0; i < n; i++) {
            a.mark(i, "done");
        }
        a.range("sorted", 0, -1);
    }

    /**
     * Move an increasing strand out of a[0..remaining-1] into `strand`: the first value, then every
     * value at least as large as the last one taken. The rest close up at the front. Returns its length.
     */
    private static int pullStrand(TracedArray a, TracedArray strand, int remaining) {
        a.pointer("read", 0);
        int first = a.get(0);
        strand.set(0, first);
        int length = 1;
        int last = first;
        int keep = 0; // values that stay are packed into a[0..keep-1]
        for (int i = 1; i < remaining; i++) {
            a.pointer("read", i);
            int value = a.get(i);
            if (value >= last) {
                strand.set(length, value);
                length++;
                last = value;
            } else {
                if (keep != i) {
                    a.set(keep, value);
                }
                keep++;
            }
        }
        a.pointer("read", -1);
        a.range("unsorted", 0, keep - 1);
        return length;
    }

    /**
     * Merge the strand with the sorted a[sortedFrom..n-1] into a[sortedFrom-length..n-1], front to back.
     * The slots just before the sorted part are free: exactly `length` values left the unsorted part.
     */
    private static void merge(TracedArray a, TracedArray strand, int length, int sortedFrom) {
        int n = a.size();
        int k = sortedFrom - length; // next slot to fill
        int i = sortedFrom; // next sorted value
        int j = 0; // next strand value
        a.range("sorted", k, n - 1);
        while (j < length) { // once the strand is used up, the rest of the sorted part is already in place
            int take = strand.get(j);
            if (i < n) {
                int here = a.get(i);
                if (here <= take) {
                    take = here;
                    i++;
                } else {
                    j++;
                }
            } else {
                j++;
            }
            a.set(k, take);
            k++;
        }
        strand.extent(0, strand.size());
    }

    public static void run(Json input, Tracer t) {
        sort(t.array("a", input.get("values")), t);
    }
}

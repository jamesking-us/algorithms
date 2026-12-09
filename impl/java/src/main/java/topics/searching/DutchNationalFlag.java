// Dutch national flag: sort an array of 0s, 1s and 2s in one pass with three pointers.
package topics.searching;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class DutchNationalFlag {
    private DutchNationalFlag() {}

    /**
     * Rearrange a, whose values are 0, 1 and 2, into all 0s, then all 1s, then all 2s.
     *
     * <p>a[0 .. low-1] holds 0s, a[low .. mid-1] holds 1s, a[mid .. high] is not yet looked at,
     * and a[high+1 .. n-1] holds 2s.
     */
    public static void threeWayPartition(TracedArray a) {
        int low = 0;
        int mid = 0;
        int high = a.size() - 1;
        a.range("unknown", mid, high);
        a.pointer("low", low);
        a.pointer("mid", mid);
        a.pointer("high", high);
        while (mid <= high) {
            int value = a.get(mid);
            if (value == 0) {
                a.swap(low, mid); // the 0 joins the 0s; the 1 it displaces moves to the end of the 1s
                a.mark(mid, "visited");
                a.mark(low, "done");
                low++;
                mid++;
                a.pointer("low", low);
                a.pointer("mid", mid);
            } else if (value == 1) {
                a.mark(mid, "visited");
                mid++;
                a.pointer("mid", mid);
            } else {
                a.swap(mid, high); // the 2 joins the 2s; what comes back is not yet looked at
                a.mark(high, "done");
                high--;
                a.pointer("high", high);
            }
            a.range("unknown", mid, high);
        }
    }

    public static void run(Json input, Tracer t) {
        threeWayPartition(t.array("a", input.get("values")));
    }
}

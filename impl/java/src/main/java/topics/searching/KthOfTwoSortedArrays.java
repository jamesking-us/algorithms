// The k-th smallest of two sorted arrays: compare the (k/2)-th candidates of each and discard up to k/2
// values that cannot be the answer, until k is 1 or one array runs out.
package topics.searching;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class KthOfTwoSortedArrays {
    private KthOfTwoSortedArrays() {}

    /** Return the k-th smallest value (k from 1) of the sorted arrays a and b together. */
    public static int kthSmallest(TracedArray a, TracedArray b, Tracer t, int k) {
        int i = 0; // a[..i-1] and b[..j-1] are discarded: all of them are among the k-1 smallest
        int j = 0;
        t.set("k", k);
        a.range("candidates", i, a.size() - 1);
        b.range("candidates", j, b.size() - 1);
        while (true) {
            if (i == a.size()) {
                t.note("a is used up: the answer is the " + ordinal(k) + " value left in b");
                b.mark(j + k - 1, "path");
                return b.get(j + k - 1);
            }
            if (j == b.size()) {
                t.note("b is used up: the answer is the " + ordinal(k) + " value left in a");
                a.mark(i + k - 1, "path");
                return a.get(i + k - 1);
            }
            if (k == 1) {
                int front = a.get(i);
                int other = b.get(j);
                t.note("k is 1: the answer is the smaller of the two front values");
                if (front <= other) {
                    a.mark(i, "path");
                    return front;
                }
                b.mark(j, "path");
                return other;
            }
            int half = k / 2;
            // Look k/2 values into each array, or at its last value if it is shorter.
            int p = Math.min(i + half, a.size()) - 1;
            int q = Math.min(j + half, b.size()) - 1;
            a.pointer("probe", p);
            b.pointer("probe", q);
            int x = a.get(p);
            int y = b.get(q);
            if (x <= y) {
                // Only a[i..p-1] and values in b[j..q-1] can come before a[p]: at most k - 2 of them, so a[p]
                // and everything before it are among the k - 1 smallest and none of them is the k-th.
                t.note(x + " <= " + y + ": a[" + i + ".." + p + "] are all among the smallest " + (k - 1)
                        + "; discard them");
                for (int s = i; s <= p; s++) {
                    a.mark(s, "rejected");
                }
                k -= p - i + 1;
                i = p + 1;
                a.range("candidates", i, a.size() - 1);
            } else {
                t.note(y + " < " + x + ": b[" + j + ".." + q + "] are all among the smallest " + (k - 1)
                        + "; discard them");
                for (int s = j; s <= q; s++) {
                    b.mark(s, "rejected");
                }
                k -= q - j + 1;
                j = q + 1;
                b.range("candidates", j, b.size() - 1);
            }
            t.set("k", k);
            a.pointer("probe", -1);
            b.pointer("probe", -1);
        }
    }

    /** 1st, 2nd, 3rd, 4th, ..., 11th, 12th, 13th, ..., 21st. */
    static String ordinal(int k) {
        if (k % 100 == 11 || k % 100 == 12 || k % 100 == 13) {
            return k + "th";
        }
        return switch (k % 10) {
            case 1 -> k + "st";
            case 2 -> k + "nd";
            case 3 -> k + "rd";
            default -> k + "th";
        };
    }

    public static void run(Json input, Tracer t) {
        TracedArray a = t.array("a", input.get("a"));
        TracedArray b = t.array("b", input.get("b"));
        kthSmallest(a, b, t, input.get("k").asInt());
    }
}

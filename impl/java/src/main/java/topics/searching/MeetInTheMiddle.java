// Meet in the middle: subset sum by listing the sums of each half and matching them up.
package topics.searching;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.StringJoiner;

public final class MeetInTheMiddle {
    private MeetInTheMiddle() {}

    /**
     * Fill sums with the sum of every subset of values[lo .. hi - 1], in no particular order.
     *
     * <p>Entry {@code mask} is the subset that holds values[lo + k] exactly when bit k of mask is set.
     */
    public static void subsetSums(TracedArray values, int lo, int hi, TracedArray sums) {
        sums.set(0, 0);
        int size = 1;
        for (int k = 0; k < hi - lo; k++) {
            values.pointer("item", lo + k);
            int value = values.get(lo + k);
            for (int mask = 0; mask < size; mask++) { // every subset so far, now with the item added
                int total = sums.get(mask);
                sums.set(size + mask, total + value);
            }
            size *= 2;
        }
        values.pointer("item", -1);
    }

    /**
     * Fill sums with the sum of every subset of values[lo .. hi - 1], in increasing order.
     *
     * <p>masks[j] becomes the subset whose sum ends up at j: bit k is set when it holds values[lo + k].
     */
    public static void sortedSubsetSums(TracedArray values, int lo, int hi, TracedArray sums, int[] masks) {
        sums.set(0, 0);
        masks[0] = 0;
        int size = 1;
        for (int k = 0; k < hi - lo; k++) {
            values.pointer("item", lo + k);
            int value = values.get(lo + k);
            // The old sums, and the old sums plus the item, are two sorted lists. Merge them from
            // the back, so that no old sum is overwritten before it is read.
            int i = size - 1;
            int j = size - 1;
            for (int out = 2 * size - 1; out >= 0; out--) {
                if (j < 0) {
                    break; // the old sums that are left are already in place
                }
                int withItem = sums.get(j) + value;
                if (i >= 0) {
                    int without = sums.get(i);
                    if (without > withItem) {
                        sums.set(out, without);
                        masks[out] = masks[i];
                        i--;
                        continue;
                    }
                }
                sums.set(out, withItem);
                masks[out] = masks[j] | (1 << k);
                j--;
            }
            size *= 2;
        }
        values.pointer("item", -1);
    }

    /** Binary search the sorted sums for need; return its index or -1. */
    private static int find(TracedArray sums, int need) {
        int lo = 0;
        int hi = sums.size() - 1;
        while (lo <= hi) {
            int mid = lo + (hi - lo) / 2;
            sums.pointer("mid", mid);
            int value = sums.get(mid);
            if (value == need) {
                return mid;
            }
            if (value < need) {
                lo = mid + 1;
            } else {
                hi = mid - 1;
            }
        }
        sums.pointer("mid", -1);
        return -1;
    }

    /** The indices that a subset mask of the half starting at lo picks. */
    private static List<Integer> chosen(int lo, int mask) {
        List<Integer> picked = new ArrayList<>();
        for (int k = 0; mask > 0; k++) {
            if (mask % 2 == 1) {
                picked.add(lo + k);
            }
            mask /= 2;
        }
        return picked;
    }

    /** Is there a subset of values that adds up to target? */
    public static boolean subsetSum(TracedArray values, Tracer t, int target) {
        t.set("target", target);
        int n = values.size();
        int half = n / 2;
        values.range("left half", 0, half - 1);
        values.range("right half", half, n - 1);
        t.set("brute force sums", 1 << n);
        t.set("sums listed", (1 << half) + (1 << (n - half)));

        TracedArray left = t.array("left sums", new int[1 << half]);
        subsetSums(values, 0, half, left);
        TracedArray right = t.array("right sums", new int[1 << (n - half)]);
        int[] rightSubsets = new int[right.size()];
        sortedSubsetSums(values, half, n, right, rightSubsets);

        // For each left sum, the right half must supply exactly what is missing.
        for (int i = 0; i < left.size(); i++) {
            left.pointer("i", i);
            int need = target - left.get(i);
            t.set("need", need);
            int j = find(right, need);
            if (j >= 0) {
                left.mark(i, "path");
                right.mark(j, "path");
                List<Integer> picked = chosen(0, i);
                picked.addAll(chosen(half, rightSubsets[j]));
                StringJoiner subset = new StringJoiner(" + ");
                for (int index : picked) {
                    values.mark(index, "path");
                    subset.add(String.valueOf(values.peek(index)));
                }
                t.set("subset", picked.isEmpty() ? "empty" : subset.toString());
                return true;
            }
            left.mark(i, "rejected");
        }
        left.pointer("i", -1);
        t.note("No left sum has its partner on the right: no subset adds up to the target");
        return false;
    }

    public static void run(Json input, Tracer t) {
        subsetSum(t.array("values", input.get("values")), t, input.get("target").asInt());
    }
}

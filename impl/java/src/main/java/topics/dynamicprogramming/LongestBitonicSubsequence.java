// Longest bitonic subsequence: the longest run that rises and then falls, from two passes of LIS.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

public final class LongestBitonicSubsequence {
    private LongestBitonicSubsequence() {}

    /** Return the indices of a longest subsequence of a that strictly increases and then strictly decreases. */
    public static List<Integer> solve(TracedArray a, Tracer t) {
        int n = a.size();
        TracedArray rising = t.array("rising", new int[n]); // rising[i]: the longest increasing run that ends at a[i]
        TracedArray falling = t.array("falling", new int[n]); // falling[i]: the longest decreasing run that starts at a[i]
        int[] before = new int[n]; // the element before a[i] in its rising run, or -1
        int[] after = new int[n]; // the element after a[i] in its falling run, or -1
        Arrays.fill(before, -1);
        Arrays.fill(after, -1);

        // From the left: the longest increasing subsequence ending at each element.
        for (int i = 0; i < n; i++) {
            a.pointer("i", i);
            int best = 1;
            for (int j = 0; j < i; j++) {
                if (a.less(j, i)) {
                    int candidate = rising.get(j) + 1;
                    if (candidate > best) {
                        best = candidate;
                        before[i] = j;
                    }
                }
            }
            rising.set(i, best);
        }

        // From the right: the longest decreasing subsequence starting at each element.
        for (int i = n - 1; i >= 0; i--) {
            a.pointer("i", i);
            int best = 1;
            for (int j = i + 1; j < n; j++) {
                if (a.less(j, i)) {
                    int candidate = falling.get(j) + 1;
                    if (candidate > best) {
                        best = candidate;
                        after[i] = j;
                    }
                }
            }
            falling.set(i, best);
        }
        a.pointer("i", -1);

        // Join them at every possible peak; the peak is counted in both, so subtract one.
        TracedArray total = t.array("bitonic", new int[n]);
        int peak = 0;
        for (int i = 0; i < n; i++) {
            int up = rising.get(i);
            int down = falling.get(i);
            total.set(i, up + down - 1);
            if (total.peek(i) > total.peek(peak)) {
                peak = i;
            }
        }
        total.mark(peak, "done");
        a.mark(peak, "pivot");
        t.set("longest", total.peek(peak));

        // Walk back down the rising side and forward down the falling side.
        List<Integer> indices = new ArrayList<>();
        int k = before[peak];
        while (k != -1) {
            a.mark(k, "path");
            indices.add(k);
            k = before[k];
        }
        Collections.reverse(indices);
        indices.add(peak);
        k = after[peak];
        while (k != -1) {
            a.mark(k, "path");
            indices.add(k);
            k = after[k];
        }
        return indices;
    }

    public static void run(Json input, Tracer t) {
        solve(t.array("a", input.get("values")), t);
    }
}

// Longest increasing subsequence, the quadratic way: extend the best run that ends earlier.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

public final class LongestIncreasingSubsequence {
    private LongestIncreasingSubsequence() {}

    /** Return the indices of a longest strictly increasing subsequence of a. */
    public static List<Integer> solve(TracedArray a, Tracer t) {
        int n = a.size();
        TracedArray length = t.array("length", new int[n]); // length[i]: the longest increasing run that ends at a[i]
        int[] previous = new int[n]; // the element before a[i] in that run, or -1 if a[i] starts it
        Arrays.fill(previous, -1);
        int longest = 0;
        int last = -1;

        for (int i = 0; i < n; i++) {
            a.pointer("i", i);
            int best = 1; // a[i] on its own
            for (int j = 0; j < i; j++) {
                if (a.less(j, i)) {
                    int candidate = length.get(j) + 1; // put a[i] after the best run ending at a[j]
                    if (candidate > best) {
                        best = candidate;
                        previous[i] = j;
                    }
                }
            }
            length.set(i, best);
            if (best > longest) {
                longest = best;
                last = i;
            }
        }
        t.set("longest", longest);

        // Walk back through the links from the end of the longest run.
        List<Integer> indices = new ArrayList<>();
        int k = last;
        while (k != -1) {
            a.mark(k, "path");
            indices.add(k);
            k = previous[k];
        }
        Collections.reverse(indices);
        return indices;
    }

    public static void run(Json input, Tracer t) {
        solve(t.array("a", input.get("values")), t);
    }
}

// Timsort: find the runs that are already in order, then merge them, keeping the stack of runs balanced.
package topics.sorting;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.stream.Collectors;

public final class Timsort {
    private Timsort() {}

    /** A run: where it starts, and its length. */
    private record Run(int start, int length) {}

    /**
     * Sort a. Stable: equal values keep their order. Runs shorter than minRun are extended to it.
     * CPython and Java choose minRun between 32 and 64 from the length of the array.
     */
    public static void sort(TracedArray a, Tracer t, int minRun) {
        int n = a.size();
        TracedArray buffer = t.array("buffer", new int[n]); // scratch space for merging, empty between merges
        buffer.extent(0, n);
        // The stack: runs.get(0) is at the bottom and starts at index 0, each run starts where the one below ends.
        List<Run> runs = new ArrayList<>();
        int lo = 0;
        if (n > 0) {
            a.range("rest", 0, n - 1); // the part of the input that is not in a run yet
        }
        while (lo < n) {
            int length = countRun(a, t, lo);
            a.range(runName(runs.size()), lo, lo + length - 1);
            int forced = Math.min(minRun, n - lo);
            if (length < forced) {
                t.note("Only " + length + " in order: extend the run to " + forced + " values by insertion sort");
                a.range(runName(runs.size()), lo, lo + forced - 1);
                insertionSort(a, lo, lo + forced - 1, lo + length);
                length = forced;
            }
            runs.add(new Run(lo, length));
            lo += length;
            a.range("rest", lo, n - 1);
            t.set("run lengths", lengths(runs));
            mergeCollapse(a, buffer, t, runs);
        }
        if (runs.size() > 1) {
            t.note("The input is used up: merge the runs that are left, from the top of the stack down");
        }
        while (runs.size() > 1) {
            int k = runs.size() - 2;
            if (k > 0 && runs.get(k - 1).length() < runs.get(k + 1).length()) {
                k--;
            }
            mergeAt(a, buffer, t, runs, k);
        }
        if (n > 0) {
            a.range(runName(0), 0, -1);
        }
        for (int i = 0; i < n; i++) {
            a.mark(i, "done");
        }
    }

    /** Length of the run that starts at lo. A strictly falling run is reversed, so every run ends up rising. */
    private static int countRun(TracedArray a, Tracer t, int lo) {
        int n = a.size();
        int hi = lo + 1;
        if (hi == n) {
            return 1;
        }
        if (a.less(hi, lo)) {
            // Falling. It must fall strictly: reversing a run that held equal values would swap their order.
            while (hi + 1 < n && a.less(hi + 1, hi)) {
                hi++;
            }
            t.note("Positions " + lo + " to " + hi + " fall strictly: reverse them to make a rising run");
            for (int i = lo, j = hi; i < j; i++, j--) {
                a.swap(i, j);
            }
        } else {
            while (hi + 1 < n && !a.less(hi + 1, hi)) {
                hi++;
            }
        }
        return hi - lo + 1;
    }

    /**
     * Sort a[lo..hi], given that a[lo..start-1] is sorted already. (Real Timsort finds each place by binary search.)
     */
    private static void insertionSort(TracedArray a, int lo, int hi, int start) {
        for (int i = start; i <= hi; i++) {
            int j = i;
            while (j > lo && a.less(j, j - 1)) {
                a.swap(j - 1, j);
                j--;
            }
        }
    }

    /**
     * Merge until, reading down the stack, each run is longer than the one above it
     * and longer than the two above it together.
     */
    private static void mergeCollapse(TracedArray a, TracedArray buffer, Tracer t, List<Run> runs) {
        while (runs.size() > 1) {
            int k = runs.size() - 2; // runs[k] and runs[k + 1] are the top two
            int x = runs.get(k).length();
            int y = runs.get(k + 1).length();
            String reason;
            if (k > 0 && runs.get(k - 1).length() <= x + y) {
                int w = runs.get(k - 1).length();
                reason = "Lengths " + w + ", " + x + ", " + y + ": " + w + " is not more than " + x + " + " + y;
                if (w < y) {
                    k--; // merge the middle run into the shorter of its neighbours
                }
            } else if (k > 1 && runs.get(k - 2).length() <= runs.get(k - 1).length() + x) {
                int v = runs.get(k - 2).length();
                int w = runs.get(k - 1).length();
                reason = "Lengths " + v + ", " + w + ", " + x + ": " + v + " is not more than " + w + " + " + x;
                if (w < y) {
                    k--;
                }
            } else if (x <= y) {
                reason = "Lengths " + x + ", " + y + ": " + x + " is not more than " + y;
            } else {
                break;
            }
            t.note(reason + ". Merge the " + runName(k) + " with the " + runName(k + 1));
            mergeAt(a, buffer, t, runs, k);
        }
    }

    /** Merge runs[k] with runs[k + 1], the run that follows it in the array, and close the gap in the stack. */
    private static void mergeAt(TracedArray a, TracedArray buffer, Tracer t, List<Run> runs, int k) {
        Run left = runs.get(k);
        Run right = runs.get(k + 1);
        merge(a, buffer, left.start(), right.start(), right.start() + right.length() - 1);
        runs.set(k, new Run(left.start(), left.length() + right.length()));
        runs.remove(k + 1);
        a.range(runName(runs.size()), 0, -1);
        for (int i = k; i < runs.size(); i++) {
            a.range(runName(i), runs.get(i).start(), runs.get(i).start() + runs.get(i).length() - 1);
        }
        t.set("run lengths", lengths(runs));
    }

    /** Merge the sorted runs a[lo..mid-1] and a[mid..hi]: copy both into the buffer and write them back in order. */
    private static void merge(TracedArray a, TracedArray buffer, int lo, int mid, int hi) {
        int left = mid - lo;
        int count = hi - lo + 1;
        buffer.range("left run", 0, left - 1);
        buffer.range("right run", left, count - 1);
        for (int c = 0; c < count; c++) {
            buffer.set(c, a.get(lo + c));
        }
        int i = 0;
        int j = left;
        int k = lo;
        while (i < left) { // once the left run is used up, what remains of the right run is already in place
            // Take from the right run only if its value is strictly smaller, so equal values keep their order.
            if (j < count && buffer.less(j, i)) {
                a.set(k, buffer.get(j));
                j++;
            } else {
                a.set(k, buffer.get(i));
                i++;
            }
            k++;
        }
        buffer.range("left run", 0, -1);
        buffer.range("right run", 0, -1);
        buffer.extent(0, buffer.size());
    }

    /** What the run at this height of the stack is called on screen: "1st run" is the bottom one. */
    private static String runName(int depth) {
        String[] suffixes = {"st", "nd", "rd"};
        return (depth + 1) + (depth < 3 ? suffixes[depth] : "th") + " run";
    }

    private static String lengths(List<Run> runs) {
        return runs.stream().map(run -> String.valueOf(run.length())).collect(Collectors.joining(", "));
    }

    public static void run(Json input, Tracer t) {
        sort(t.array("a", input.get("values")), t, input.get("min_run").asInt());
    }
}

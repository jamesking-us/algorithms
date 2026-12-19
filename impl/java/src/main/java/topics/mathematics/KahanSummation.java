// Kahan summation: carry the low-order part that each floating-point addition rounds away in a second variable,
// the compensation, and feed it back into the next addition. Compared with adding naively, adding the smallest
// first and adding in pairs, against the exact sum.
//
// The terms are whole numbers, so every sum the doubles produce is a whole number too, and the exact sum is
// computed with 64-bit integers. Doubles hold every whole number up to 2^53 exactly; above it they are 2 apart.
package topics.mathematics;

import algoviz.Json;
import algoviz.PlotOptions;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.List;

public final class KahanSummation {
    private KahanSummation() {}

    /** The sum of values[lo..hi), as the sum of its two halves. */
    static double pairwise(double[] values, int lo, int hi) {
        if (hi - lo == 1) {
            return values[lo];
        }
        int mid = (lo + hi) / 2;
        double left = pairwise(values, lo, mid);
        double right = pairwise(values, mid, hi);
        return left + right;
    }

    /** The terms in order of size, smallest first, ties in their original order (insertion sort). */
    static long[] smallestFirst(long[] terms) {
        long[] order = terms.clone();
        for (int i = 1; i < order.length; i++) {
            int k = i;
            while (k > 0 && Math.abs(order[k - 1]) > Math.abs(order[k])) {
                long swap = order[k - 1];
                order[k - 1] = order[k];
                order[k] = swap;
                k--;
            }
        }
        return order;
    }

    /**
     * Add the terms four ways and return the error of each (naive, smallest first, pairwise and Kahan), and last
     * the error of the double nearest to the exact sum.
     */
    static long[] summation(long[] terms, Tracer t) {
        int n = terms.length;
        TracedPlot chart = t.plot("running error", List.of("naive", "smallest first", "Kahan", "compensation"),
                "terms added", "computed - exact",
                new PlotOptions().steps("naive", "smallest first", "Kahan", "compensation"));
        TracedGrid table = t.table("results", List.of("naive", "smallest first", "pairwise", "Kahan", "nearest double"),
                List.of("error"));
        long[] ordered = smallestFirst(terms);
        long exact = 0; // the true running sum, in 64-bit integers
        long exactSorted = 0;
        double naive = 0.0;
        double sortedSum = 0.0;
        double total = 0.0; // Kahan's running sum
        double c = 0.0; // Kahan's compensation: minus the part of the sum that has been rounded away
        for (int i = 0; i < n; i++) {
            double x = (double) terms[i];
            exact += terms[i];
            exactSorted += ordered[i];
            naive = naive + x;
            sortedSum = sortedSum + (double) ordered[i];
            double y = x - c; // the term, corrected by what the last addition lost
            double s = total + y; // big + small: the low bits of y are lost here
            c = (s - total) - y; // (what was really added) - (what we meant to add)
            total = s;
            chart.add("naive", i + 1, (long) naive - exact);
            chart.add("smallest first", i + 1, (long) sortedSum - exactSorted);
            chart.add("Kahan", i + 1, (long) total - exact);
            chart.add("compensation", i + 1, -(long) c);
        }
        double[] values = new double[n];
        for (int i = 0; i < n; i++) {
            values[i] = (double) terms[i];
        }
        double inPairs = pairwise(values, 0, n);
        long[] results = {(long) naive, (long) sortedSum, (long) inPairs, (long) total};
        long[] errors = new long[5];
        for (int row = 0; row < 4; row++) {
            long error = results[row] - exact;
            errors[row] = error;
            table.set(row, 0, (int) error);
            table.mark(row, 0, error == 0 ? "done" : "rejected");
        }
        long nearest = (long) (double) exact; // the exact sum rounded once: the best any sum of doubles can return
        table.set(4, 0, (int) (nearest - exact));
        t.set("exact sum", Long.toString(exact));
        errors[4] = nearest - exact;
        return errors;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Exact");
        t.legend("rejected", "Off");
        List<Json> listed = input.get("terms").asList();
        long[] terms = new long[listed.size()];
        for (int i = 0; i < terms.length; i++) {
            terms[i] = listed.get(i).asLong();
        }
        t.note("Add " + terms.length + " whole numbers in doubles. Up to 2^53 = 9007199254740992 doubles are 1 apart, above it "
                + "2 apart, and so on: a sum that falls between two doubles is rounded to the nearer one");
        long[] errors = summation(terms, t);
        t.set("naive error", errors[0]);
        t.set("Kahan error", errors[3]);
        t.note("Off by: naive " + errors[0] + ", smallest first " + errors[1] + ", pairwise " + errors[2] + ", Kahan "
                + errors[3]);
        if (errors[4] == 0) {
            t.note("The exact sum is itself a double, so a perfect method would be off by 0");
        } else {
            t.note("The exact sum falls between two doubles: the nearer is off by " + errors[4]
                    + ", and no method can do better");
        }
        if (errors[3] != errors[4]) {
            long size = 0;
            for (long v : terms) {
                size += Math.abs(v);
            }
            t.note("Kahan's promise is an error of about two roundings of the sum of the sizes of the terms, " + size
                    + " here, not of the sum itself: when terms cancel, the compensation is rounded away too");
        }
    }
}

// Continued fractions: write x as a0 + 1/(a1 + 1/(a2 + ...)), and cut the expansion short for the best
// rational approximations of x.
//
// Each term is the whole part of what is left, and the next step expands one over the fractional part.
// For a fraction this is Euclid's algorithm. For (P + √D)/Q it stays exact in whole numbers, because
// one over such a number is again of that form. The convergents p/q, the expansion cut after each term,
// come from p_k = a_k·p_(k−1) + p_(k−2), and likewise for q, and they close in on x from alternate sides.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ContinuedFractions {
    private ContinuedFractions() {}

    // The columns of the table.
    private static final int TOP = 0;
    private static final int BOTTOM = 1;
    private static final int A = 2;
    private static final int P = 3;
    private static final int Q = 4;
    private static final int VALUE = 5;
    private static final int ERROR = 6;

    /**
     * The square root by Newton's iteration.
     * Written out, with a fixed number of steps, so that all four languages of this site compute
     * exactly the same digits. In your own code, call the library's sqrt.
     */
    public static double squareRoot(double value) {
        if (value <= 0.0) {
            return 0.0;
        }
        double root = (value + 1.0) / 2.0; // never below the true root
        for (int step = 0; step < 60; step++) {
            root = (root + value / root) / 2.0;
        }
        return root;
    }

    /** The largest whole number whose square is at most n. */
    public static int wholeRoot(int n) {
        int s = 0;
        while ((long) (s + 1) * (s + 1) <= n) {
            s++;
        }
        return s;
    }

    /** Record term a in row k, and the convergent it completes: p_k = a·p_(k−1) + p_(k−2), likewise q. */
    private static void addConvergent(TracedGrid table, TracedPlot chart, int k, int a, List<long[]> convergents,
            double x) {
        long[] before = convergents.get(convergents.size() - 1);
        long[] two = convergents.get(convergents.size() - 2);
        long p = a * before[0] + two[0];
        long q = a * before[1] + two[1];
        convergents.add(new long[] {p, q});
        table.set(k, A, a);
        table.set(k, P, (int) p);
        table.set(k, Q, (int) q);
        double value = (double) p / (double) q;
        table.setReal(k, VALUE, value);
        chart.add("p/q", k, value);
        table.setReal(k, ERROR, value - x); // the sign alternates: below x, above, below, ...
        if (value == x) {
            table.mark(k, VALUE, "path");
        }
    }

    private static List<long[]> start() {
        List<long[]> convergents = new ArrayList<>();
        convergents.add(new long[] {0, 1}); // p_(−2)/q_(−2) and p_(−1)/q_(−1), which start the recurrence
        convergents.add(new long[] {1, 0});
        return convergents;
    }

    /** Return the terms of numerator/denominator (both positive): Euclid's algorithm, keeping the quotients. */
    public static List<Integer> expandFraction(int numerator, int denominator, TracedGrid table, TracedPlot chart,
            Tracer t) {
        double x = (double) numerator / (double) denominator;
        List<long[]> convergents = start();
        List<Integer> terms = new ArrayList<>();
        int top = numerator;
        int bottom = denominator;
        int k = 0;
        while (bottom != 0) {
            table.set(k, TOP, top);
            table.set(k, BOTTOM, bottom);
            int a = top / bottom; // the whole part of top/bottom
            terms.add(a);
            addConvergent(table, chart, k, a, convergents, x);
            int rest = top - a * bottom; // one over the fractional part: bottom/(top mod bottom)
            top = bottom;
            bottom = rest;
            k++;
        }
        t.note("The remainder is 0 after " + k
                + " terms: a fraction has a finite expansion, and its last convergent is the fraction in lowest terms");
        return terms;
    }

    /**
     * Return the first count terms of (p0 + √d)/q0.
     * d is not a perfect square, q0 > 0 divides d − p0², and the number is √d itself (p0 = 0, q0 = 1) or
     * reduced (above 1, with its conjugate (p0 − √d)/q0 between −1 and 0). Then every P and Q stays positive.
     */
    public static List<Integer> expandQuadratic(int p0, int d, int q0, int count, TracedGrid table, TracedPlot chart,
            Tracer t) {
        double x = (p0 + squareRoot(d)) / q0;
        int s = wholeRoot(d);
        List<long[]> convergents = start();
        List<Integer> terms = new ArrayList<>();
        int p = p0;
        int q = q0;
        for (int k = 0; k < count; k++) {
            table.set(k, TOP, p);
            table.set(k, BOTTOM, q);
            int a = (p + s) / q; // the whole part of (p + √d)/q, since √d lies between s and s + 1
            terms.add(a);
            addConvergent(table, chart, k, a, convergents, x);
            // (p + √d)/q − a = (√d − (a·q − p))/q, and one over it is (a·q − p + √d) / ((d − (a·q − p)²)/q).
            p = a * q - p;
            q = (d - p * p) / q;
        }
        t.note("The terms of a quadratic irrational repeat for ever: Lagrange's theorem");
        return terms;
    }

    /** How many terms a fraction has, so that the table has a row for each. */
    public static int countTerms(int numerator, int denominator) {
        int count = 0;
        while (denominator != 0) {
            int rest = numerator % denominator;
            numerator = denominator;
            denominator = rest;
            count++;
        }
        return count;
    }

    public static void run(Json input, Tracer t) {
        t.legend("path", "Exactly x");
        TracedPlot chart = t.plot("convergents", List.of("p/q", "x"), "k", "value");
        boolean fraction = input.has("numerator");
        double x;
        int rows;
        String top;
        String bottom;
        if (fraction) {
            x = (double) input.get("numerator").asInt() / (double) input.get("denominator").asInt();
            rows = countTerms(input.get("numerator").asInt(), input.get("denominator").asInt());
            top = "dividend";
            bottom = "divisor";
        } else {
            x = (input.get("P").asInt() + squareRoot(input.get("D").asInt())) / input.get("Q").asInt();
            rows = input.get("terms").asInt();
            top = "P";
            bottom = "Q";
        }
        t.set("x", x);
        chart.add("x", 0, x);
        chart.add("x", rows - 1, x);
        List<String> labels = new ArrayList<>();
        for (int k = 0; k < rows; k++) {
            labels.add(String.valueOf(k));
        }
        TracedGrid table = t.table("expansion", labels, List.of(top, bottom, "a", "p", "q", "p/q", "p/q - x"));
        if (fraction) {
            expandFraction(input.get("numerator").asInt(), input.get("denominator").asInt(), table, chart, t);
        } else {
            expandQuadratic(input.get("P").asInt(), input.get("D").asInt(), input.get("Q").asInt(), rows, table, chart,
                    t);
        }
    }
}

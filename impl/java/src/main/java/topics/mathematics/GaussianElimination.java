// Gaussian elimination: solve a system of linear equations by clearing one column at a time, in whole numbers.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class GaussianElimination {
    private GaussianElimination() {}

    /** Exchange two equations. The system keeps the same solutions. */
    private static void swapRows(TracedGrid m, int a, int b) {
        for (int j = 0; j < m.cols(); j++) {
            int upper = m.value(a, j);
            int lower = m.value(b, j);
            m.set(a, j, lower);
            m.set(b, j, upper);
        }
    }

    /** The fraction in lowest terms, such as -3/2, or as a whole number when the denominator is 1. */
    public static String fractionText(long numerator, long denominator) {
        long a = Math.abs(numerator), b = Math.abs(denominator);
        while (b != 0) {
            long rest = a % b;
            a = b;
            b = rest;
        }
        long sign = (numerator < 0) != (denominator < 0) ? -1 : 1;
        long top = sign * (Math.abs(numerator) / a), bottom = Math.abs(denominator) / a;
        return bottom == 1 ? String.valueOf(top) : top + "/" + bottom;
    }

    /**
     * Solve n equations in n unknowns. Row i of m holds the coefficients of equation i, then its right-hand side.
     * Return the unknowns as fractions in lowest terms, or null if the equations do not have exactly one
     * solution. Every step stays in whole numbers (Bareiss's form of elimination), so nothing is rounded.
     */
    public static List<String> solve(TracedGrid m, List<String> names, Tracer t) {
        int n = m.rows();
        long previous = 1; // the pivot of the step before; every entry a step computes is divisible by it
        for (int k = 0; k < n; k++) {
            // Partial pivoting: of the entries in column k on or below the diagonal, take the largest in size.
            int pivotRow = k;
            int largest = Math.abs(m.get(k, k));
            for (int i = k + 1; i < n; i++) {
                int size = Math.abs(m.get(i, k));
                if (size > largest) {
                    pivotRow = i;
                    largest = size;
                }
            }
            if (largest == 0) {
                for (int i = k; i < n; i++) {
                    m.mark(i, k, "rejected");
                }
                t.note("No equation is left to fix " + names.get(k) + ": the system does not have exactly one solution");
                return null;
            }
            if (pivotRow != k) {
                t.note("Swap rows " + (k + 1) + " and " + (pivotRow + 1) + " to bring " + m.value(pivotRow, k)
                        + " onto the diagonal");
                swapRows(m, k, pivotRow);
            }
            m.mark(k, k, "pivot");
            long pivot = m.value(k, k);

            // Clear column k below the pivot: pivot times the row, minus the row's own entry times the pivot row.
            for (int i = k + 1; i < n; i++) {
                long factor = m.get(i, k);
                for (int j = k + 1; j <= n; j++) {
                    long above = m.get(k, j);
                    long here = m.get(i, j);
                    m.set(i, j, (int) ((pivot * here - factor * above) / previous)); // the division leaves no remainder
                }
                m.set(i, k, 0);
            }
            previous = pivot;
        }

        // Back-substitution, last equation first. The last pivot is a common denominator for every unknown.
        long common = m.value(n - 1, n - 1);
        long[] numerators = new long[n]; // unknown i is numerators[i] / common
        String[] solution = new String[n];
        for (int i = n - 1; i >= 0; i--) {
            long total = common * m.get(i, n);
            for (int j = i + 1; j < n; j++) {
                total -= m.get(i, j) * numerators[j]; // move the unknowns already found to the right-hand side
            }
            numerators[i] = total / m.get(i, i); // again without remainder
            m.mark(i, i, "done");
            solution[i] = fractionText(numerators[i], common);
            t.set(names.get(i), solution[i]);
        }
        return List.of(solution);
    }

    public static void run(Json input, Tracer t) {
        Json system = input.get("system");
        TracedGrid m = t.grid("matrix", system);
        List<String> names = new ArrayList<>();
        for (Json name : system.get("col_labels").asList()) {
            names.add(name.asString());
        }
        solve(m, names, t);
    }
}

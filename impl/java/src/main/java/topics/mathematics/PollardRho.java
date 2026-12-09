// Pollard's rho: find a factor of n by following x → x² + c (mod n) at two speeds until the gap between them shares a factor with n.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class PollardRho {
    private PollardRho() {}

    private static final int X = 0, Y = 1, GAP = 2, GCD = 3, X_MOD = 4, Y_MOD = 5; // the columns of each attempt's table
    private static final int MOST_ATTEMPTS = 20;

    public static int gcd(int a, int b) {
        while (b != 0) {
            int r = a % b;
            a = b;
            b = r;
        }
        return a;
    }

    /** The next number in the sequence. n is below 2^31, so x·x is below 2^62. */
    public static int step(int x, int c, int n) {
        return (int) (((long) x * x + c) % n);
    }

    /** How many steps the attempt with this c takes, so that its table has a row for each. */
    public static int countSteps(int n, int c, int start) {
        int x = start, y = start;
        int d = 1;
        int steps = 0;
        while (d == 1) {
            x = step(x, c, n);
            y = step(step(y, c, n), c, n);
            d = gcd(Math.abs(x - y), n);
            steps++;
        }
        return steps;
    }

    /** Run one attempt: return a factor of n found by Floyd's cycle detection, or n itself if the attempt fails. */
    public static int attempt(int n, int c, int start, Tracer t) {
        int rows = countSteps(n, c, start) + 1;
        List<String> rowLabels = new ArrayList<>();
        for (int i = 0; i < rows; i++) {
            rowLabels.add(String.valueOf(i));
        }
        TracedGrid table = t.table("c = " + c, rowLabels, List.of("x", "y", "|x − y|", "gcd", "x mod p", "y mod p"));
        int x = start, y = start; // the tortoise x moves one step at a time, the hare y two
        table.set(0, X, x);
        table.set(0, Y, y);
        int d = 1;
        int i = 0;
        while (d == 1) {
            x = step(x, c, n);
            y = step(step(y, c, n), c, n);
            i++;
            table.set(i, X, x);
            table.set(i, Y, y);
            int gap = Math.abs(x - y);
            table.set(i, GAP, gap);
            // Modulo an unknown prime factor p the sequence repeats long before it does modulo n. Once x and y
            // have met modulo p, p divides their gap, and the greatest common divisor gives it away.
            d = gcd(gap, n);
            table.set(i, GCD, d);
        }
        if (d == n) {
            table.mark(i, GCD, "rejected");
            t.note("x and y met modulo n itself, so the gcd is " + n + ": no factor this time. Try again with c = " + (c + 1));
            return d;
        }
        table.mark(i, GCD, "path");
        t.note(d + " divides " + n + ". Modulo " + d + ", the two sequences had already met while x and y were still different");
        for (int row = 0; row < rows; row++) {
            table.set(row, X_MOD, table.value(row, X) % d);
            table.set(row, Y_MOD, table.value(row, Y) % d);
        }
        table.mark(i, X_MOD, "path");
        table.mark(i, Y_MOD, "path");
        return d;
    }

    /** Return a factor of n other than 1 and n, or n if every attempt fails. n must be odd, composite and below 2^31. */
    public static int pollardRho(int n, int start, Tracer t) {
        for (int c = 1; c <= MOST_ATTEMPTS; c++) {
            t.set("c", c);
            int d = attempt(n, c, start, t);
            if (d != n) {
                t.note(n + " = " + d + " × " + (n / d));
                return d;
            }
        }
        return n;
    }

    public static void run(Json input, Tracer t) {
        pollardRho(input.get("n").asInt(), input.get("start").asInt(), t);
    }
}

// Reed-Solomon code over a small prime field. The k data symbols are the values of a polynomial of
// degree below k at x = 0, 1, ..., k - 1; the sender adds its values at more points, n in all. Any k
// of the n symbols fix the polynomial, so the receiver rebuilds the lost ones by Lagrange
// interpolation. All arithmetic is modulo the prime, where dividing means multiplying by an inverse.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/** One block of n symbols modulo p, of which the first k are the data. */
public final class ReedSolomonCode {
    private static final int SENT = 0, RECEIVED = 1, DECODED = 2; // rows of the symbols table
    private static final int X = 0, Y = 1, NUMERATOR = 2, DENOMINATOR = 3, INVERSE = 4, TERM = 5; // interpolation columns

    private final int p;
    private final int k;
    private final int n;
    private final Tracer t;
    private final TracedGrid symbols;
    private final TracedGrid work;
    private List<Integer> xs = new ArrayList<>(); // the k points the polynomial is being drawn through
    private List<Integer> ys = new ArrayList<>();
    private String status = "ok"; // how the last decoding ended: "ok", "too few" or "inconsistent"

    public ReedSolomonCode(int p, int k, int n, Tracer t) {
        this.p = p;
        this.k = k;
        this.n = n;
        this.t = t;
        List<String> columns = new ArrayList<>();
        for (int x = 0; x < n; x++) {
            columns.add("x=" + x);
        }
        List<String> rows = new ArrayList<>();
        for (int j = 0; j < k; j++) {
            rows.add("point " + (j + 1));
        }
        this.symbols = t.table("symbols", List.of("sent", "received", "decoded"), columns);
        this.work = t.table("interpolation", rows, List.of("x", "y", "numerator", "denominator", "inverse", "term"));
    }

    /** The number b with a * b = 1 (mod p), by the extended Euclidean algorithm. {@code a} is not a multiple of p. */
    public static int inverse(int a, int p) {
        int rOld = a;
        int r = p;
        int sOld = 1; // rOld = sOld * a (mod p) and r = s * a (mod p) throughout
        int s = 0;
        while (r != 0) {
            int q = rOld / r;
            int rNext = rOld - q * r;
            rOld = r;
            r = rNext;
            int sNext = sOld - q * s;
            sOld = s;
            s = sNext;
        }
        return (sOld % p + p) % p;
    }

    /** Take the symbols of {@code row} at the k positions {@code points} as the points that fix the polynomial. */
    private void usePoints(int row, List<Integer> points) {
        xs = points;
        ys = new ArrayList<>();
        for (int j = 0; j < points.size(); j++) {
            int x = points.get(j);
            int y = symbols.get(row, x);
            ys.add(y);
            work.set(j, X, x);
            work.set(j, Y, y);
        }
    }

    /**
     * The value at x of the one polynomial of degree below k through the k points, by Lagrange's formula: the sum
     * over the points j of y_j times the product of (x - x_m) / (x_j - x_m) over the other points m.
     */
    private int evaluate(int x) {
        int total = 0;
        for (int j = 0; j < k; j++) {
            int numerator = 1;
            int denominator = 1;
            for (int m = 0; m < k; m++) {
                if (m != j) {
                    numerator = numerator * ((x - xs.get(m) + p) % p) % p;
                    denominator = denominator * ((xs.get(j) - xs.get(m) + p) % p) % p;
                }
            }
            int inv = inverse(denominator, p);
            int term = ys.get(j) * numerator % p * inv % p;
            work.set(j, NUMERATOR, numerator);
            work.set(j, DENOMINATOR, denominator);
            work.set(j, INVERSE, inv);
            work.set(j, TERM, term);
            total = (total + term) % p;
        }
        return total;
    }

    /** The n symbols to send: the data, then the polynomial's values at x = k, ..., n - 1. */
    public int[] encode(int[] data) {
        List<Integer> first = new ArrayList<>();
        for (int x = 0; x < k; x++) {
            symbols.set(SENT, x, data[x]);
            first.add(x);
        }
        usePoints(SENT, first);
        for (int x = k; x < n; x++) {
            int value = evaluate(x);
            symbols.set(SENT, x, value);
        }
        int[] sent = new int[n];
        for (int x = 0; x < n; x++) {
            sent[x] = symbols.value(SENT, x);
        }
        return sent;
    }

    private static boolean contains(int[] values, int x) {
        for (int value : values) {
            if (value == x) {
                return true;
            }
        }
        return false;
    }

    /** Copy the block to the receiver. Erased symbols arrive as gaps; corrupted ones arrive changed, unannounced. */
    public void transmit(int[] erased, List<int[]> corrupted) {
        for (int x = 0; x < n; x++) {
            if (contains(erased, x)) {
                symbols.setText(RECEIVED, x, "?");
                symbols.mark(RECEIVED, x, "frontier");
            } else {
                symbols.set(RECEIVED, x, symbols.value(SENT, x));
            }
        }
        for (int[] pair : corrupted) {
            symbols.set(RECEIVED, pair[0], pair[1]);
            symbols.mark(RECEIVED, pair[0], "target");
        }
    }

    /** How the last call of {@link #decode} ended: "ok", "too few" or "inconsistent". */
    public String status() {
        return status;
    }

    /**
     * Rebuild the data from the symbols that arrived. The data is empty when too few symbols arrived, and not to be
     * trusted when the symbols are inconsistent; {@link #status} tells which.
     */
    public int[] decode(int[] erased) {
        List<Integer> survivors = new ArrayList<>();
        for (int x = 0; x < n; x++) {
            if (!contains(erased, x)) {
                survivors.add(x);
            }
        }
        if (survivors.size() < k) {
            t.note("Only " + survivors.size() + " symbols arrived, and " + k + " are needed. Through " + survivors.size()
                    + " points there are many polynomials of degree below " + k + ": the data cannot be recovered");
            status = "too few";
            return new int[0];
        }
        List<Integer> used = new ArrayList<>(survivors.subList(0, k));
        List<Integer> spare = new ArrayList<>(survivors.subList(k, survivors.size()));
        usePoints(RECEIVED, used);
        for (int x = 0; x < k; x++) {
            int at = used.indexOf(x);
            if (at >= 0) {
                symbols.set(DECODED, x, ys.get(at));
            } else {
                int value = evaluate(x);
                symbols.set(DECODED, x, value);
                symbols.mark(DECODED, x, "done");
            }
        }
        // Every further symbol that arrived must lie on the same polynomial.
        boolean consistent = true;
        for (int x : spare) {
            int value = evaluate(x);
            symbols.set(DECODED, x, value);
            if (value == symbols.get(RECEIVED, x)) {
                symbols.mark(DECODED, x, "visited");
            } else {
                symbols.mark(DECODED, x, "path");
                consistent = false;
            }
        }
        int[] data = new int[k];
        for (int x = 0; x < k; x++) {
            data[x] = symbols.value(DECODED, x);
        }
        if (!consistent) {
            t.note("The symbols that arrived do not lie on one polynomial of degree below " + k
                    + ": at least one is wrong. Finding which one takes more machinery than interpolation");
            status = "inconsistent";
            return data;
        }
        status = "ok";
        return data;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Erased");
        t.legend("target", "Corrupted in transit");
        t.legend("done", "Recovered");
        t.legend("visited", "Spare symbol agrees");
        t.legend("path", "Spare symbol disagrees");
        int[] data = input.get("data").asIntArray();
        int[] erased = input.get("erased").asIntArray();
        List<int[]> corrupted = new ArrayList<>();
        for (Json pair : input.get("corrupted").asList()) {
            corrupted.add(pair.asIntArray());
        }
        int prime = input.get("prime").asInt();
        int n = input.get("n").asInt();
        ReedSolomonCode code = new ReedSolomonCode(prime, data.length, n, t);
        t.set("modulus", prime);
        t.note("The " + data.length + " data symbols are the polynomial's values at x = 0 to " + (data.length - 1)
                + ". Interpolate to get its values at x = " + data.length + " to " + (n - 1));
        code.encode(data);
        code.transmit(erased, corrupted);
        if (erased.length <= n - data.length) {
            t.note("Draw the polynomial through the first " + data.length + " symbols that arrived, and read off the rest");
        }
        int[] decoded = code.decode(erased);
        if (code.status().equals("ok")) {
            if (!Arrays.equals(decoded, data)) {
                t.note("Nothing disagrees, but the data is wrong: too many symbols were corrupted for the spares to notice");
            } else if (erased.length == n - data.length) {
                t.note("The data is recovered. No spare symbol is left, so a corrupted one would have gone unnoticed");
            } else {
                t.note("The data is recovered, and every spare symbol agrees with the polynomial");
            }
        }
    }
}

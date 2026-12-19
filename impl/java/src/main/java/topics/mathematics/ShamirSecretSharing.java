// Shamir secret sharing over a small prime field. The secret is the constant term of a random polynomial of
// degree k - 1; share x is the polynomial's value at x. Any k shares rebuild the secret by Lagrange interpolation
// at x = 0, while k - 1 shares fit every possible secret equally well.
package topics.mathematics;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ShamirSecretSharing {
    private ShamirSecretSharing() {}

    // Columns of the interpolation table.
    private static final int X = 0;
    private static final int Y = 1;
    private static final int NUMERATOR = 2;
    private static final int DENOMINATOR = 3;
    private static final int INVERSE = 4;
    private static final int TERM = 5;

    /** The number b with a * b = 1 (mod p), by the extended Euclidean algorithm. `a` is not a multiple of p. */
    static int inverse(int a, int p) {
        int rOld = a;
        int r = p;
        int sOld = 1; // rOld = sOld * a (mod p) and r = s * a (mod p) throughout
        int s = 0;
        while (r != 0) {
            int q = rOld / r; // both are positive here, so this is floor division
            int rNext = rOld - q * r;
            rOld = r;
            r = rNext;
            int sNext = sOld - q * s;
            sOld = s;
            s = sNext;
        }
        return (sOld % p + p) % p;
    }

    /** A short public fingerprint of the secret: the low 16 bits of the 32-bit FNV-1a hash of its decimal digits. */
    static int checkValue(int secret) {
        int h = 0x811C9DC5; // 2166136261 as a 32-bit pattern; int arithmetic wraps like uint32
        for (char ch : Integer.toString(secret).toCharArray()) {
            h ^= ch;
            h *= 16777619;
        }
        return h & 0xFFFF;
    }

    static String hex4(int value) {
        return String.format("%04x", value);
    }

    /** The polynomial's value at x, by Horner's rule, modulo p. */
    static int evaluate(List<Integer> coefficients, int x, int p) {
        int value = 0;
        for (int j = coefficients.size() - 1; j >= 0; j--) {
            value = (value * x + coefficients.get(j)) % p;
        }
        return value;
    }

    /**
     * The value at `at` of the one polynomial of degree below xs.size() through the points, by Lagrange's formula:
     * the sum over the points j of y_j times the product of (at - x_m) / (x_j - x_m) over the other points m.
     * With a table, each point's working is shown in its row.
     */
    static int interpolate(List<Integer> xs, List<Integer> ys, int at, int p, TracedGrid work) {
        int total = 0;
        for (int j = 0; j < xs.size(); j++) {
            int numerator = 1;
            int denominator = 1;
            for (int m = 0; m < xs.size(); m++) {
                if (m != j) {
                    numerator = numerator * ((at - xs.get(m) + p) % p) % p;
                    denominator = denominator * ((xs.get(j) - xs.get(m) + p) % p) % p;
                }
            }
            int inv = inverse(denominator, p);
            int term = ys.get(j) * numerator % p * inv % p;
            if (work != null) {
                work.set(j, NUMERATOR, numerator);
                work.set(j, DENOMINATOR, denominator);
                work.set(j, INVERSE, inv);
                work.set(j, TERM, term);
            }
            total = (total + term) % p;
        }
        return total;
    }

    /** Choose the polynomial and hand out shares 1 to n. Returns the shares table. */
    static TracedGrid deal(int secret, int k, int n, int p, Prng prng, Tracer t) {
        List<Integer> coefficients = new ArrayList<>(List.of(secret));
        for (int j = 1; j < k; j++) {
            coefficients.add(prng.nextInt(p));
        }
        int[] values = new int[k];
        List<String> names = new ArrayList<>();
        for (int j = 0; j < k; j++) {
            values[j] = coefficients.get(j);
            names.add("a" + j);
        }
        t.labelledArray("coefficients", values, names);
        List<String> columns = new ArrayList<>();
        for (int x = 1; x <= n; x++) {
            columns.add("x=" + x);
        }
        TracedGrid shares = t.table("shares", List.of("dealt", "received"), columns);
        for (int x = 1; x <= n; x++) {
            shares.set(0, x - 1, evaluate(coefficients, x, p));
        }
        return shares;
    }

    /**
     * Deal the shares, then try to rebuild the secret from the ones listed in `use`. Returns what was rebuilt,
     * or -1 if too few shares were used.
     */
    static int shamir(Json input, Tracer t) {
        int p = input.get("prime").asInt();
        int k = input.get("k").asInt();
        int n = input.get("n").asInt();
        int secret = input.get("secret").asInt();
        t.set("modulus", p);
        t.note("The secret, " + secret + ", is a0, the constant term of a polynomial of degree " + (k - 1) + " whose other "
                + "coefficients are random. Share x is the polynomial's value at x, for x = 1 to " + n);
        TracedGrid shares = deal(secret, k, n, p, new Prng(input.get("seed").asLong()), t);
        int check = checkValue(secret);
        t.set("check value", hex4(check));
        int[] use = input.get("use").asIntArray();
        List<Integer> xs = new ArrayList<>();
        List<Integer> ys = new ArrayList<>();
        for (int x : use) {
            int y = shares.value(0, x - 1);
            for (Json bad : input.get("corrupt").asList()) {
                if (bad.get(0).asInt() == x) {
                    y = bad.get(1).asInt();
                }
            }
            shares.set(1, x - 1, y);
            if (y != shares.value(0, x - 1)) {
                shares.mark(1, x - 1, "target");
            }
            xs.add(x);
            ys.add(y);
        }
        if (use.length < k) {
            return guess(xs, ys, n, p, t);
        }
        List<String> rows = new ArrayList<>();
        for (int j = 0; j < k; j++) {
            rows.add("share x=" + xs.get(j));
        }
        TracedGrid work = t.table("interpolation", rows, List.of("x", "y", "numerator", "denominator", "inverse", "term"));
        t.note("Any " + k + " shares fix the polynomial. Its value at x = 0 is the secret: Lagrange's formula with x = 0");
        for (int j = 0; j < k; j++) {
            work.set(j, X, xs.get(j));
            work.set(j, Y, ys.get(j));
        }
        int rebuilt = interpolate(xs.subList(0, k), ys.subList(0, k), 0, p, work);
        t.set("rebuilt secret", rebuilt);
        if (checkValue(rebuilt) == check) {
            t.note("The rebuilt secret is " + rebuilt + ", and its fingerprint matches the check value " + hex4(check));
        } else {
            t.note("The rebuilt secret is " + rebuilt + ", but its fingerprint is " + hex4(checkValue(rebuilt))
                    + ", not the published " + hex4(check) + ": some share is wrong. Interpolation alone cannot tell which");
        }
        return rebuilt;
    }

    /**
     * With one share too few, try every candidate secret: each gives a different polynomial through the shares,
     * so each implies a different value for a share nobody has shown. All are equally possible.
     */
    static int guess(List<Integer> xs, List<Integer> ys, int n, int p, Tracer t) {
        int unseen = 1; // the first share not shown
        while (unseen < n && xs.contains(unseen)) {
            unseen++;
        }
        t.note("Only " + xs.size() + " shares. Try each possible secret s: the polynomial through (0, s) and the shares "
                + "exists for every s. Below, the value it gives share " + unseen);
        List<String> labels = new ArrayList<>();
        for (int s = 0; s < p; s++) {
            labels.add(Integer.toString(s));
        }
        TracedArray implied = t.labelledArray("share " + unseen + " for each guess", new int[p], labels);
        for (int s = 0; s < p; s++) {
            List<Integer> withX = new ArrayList<>(List.of(0));
            withX.addAll(xs);
            List<Integer> withY = new ArrayList<>(List.of(s));
            withY.addAll(ys);
            int value = interpolate(withX, withY, unseen, p, null);
            implied.set(s, value);
        }
        t.note("Every guess fits, and each gives share " + unseen + " a different value: the " + xs.size()
                + " shares say nothing at all about the secret");
        return -1;
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "Corrupted");
        shamir(input, t);
    }
}

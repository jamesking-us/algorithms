// Baby-step giant-step: solve a^x ≡ b (mod p) in about √p steps instead of p.
//
// Write the unknown exponent as x = i·m + j with m about √p and 0 ≤ i, j < m. Then a^x = b becomes
// a^j = b · a^(−m·i). Store the m baby steps a^0, a^1, ..., a^(m−1) in a hash table, then take giant
// steps b, b·a^(−m), b·a^(−2m), ... and look each one up. The first match gives x.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedBuckets;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.OptionalInt;

public final class BabyStepGiantStep {
    private BabyStepGiantStep() {}

    private static final int BABY = 0; // the rows of the steps table
    private static final int GIANT = 1;

    /** base to the power exponent, modulo modulus, by repeated squaring. The modulus is below 2^31. */
    public static long powerMod(long base, long exponent, long modulus) {
        long result = 1 % modulus;
        base %= modulus;
        while (exponent > 0) {
            if (exponent % 2 == 1) {
                result = result * base % modulus;
            }
            base = base * base % modulus;
            exponent /= 2;
        }
        return result;
    }

    /** The exponent stored with key in the table, or −1 if key is not there. */
    private static int find(TracedBuckets table, int key) {
        int bucket = key % table.count();
        table.probe(bucket);
        for (int i = 0; i < table.size(bucket); i++) {
            if (table.key(bucket, i) == key) {
                return table.value(bucket, i);
            }
        }
        return -1;
    }

    /**
     * Return the smallest x ≥ 0 with a^x ≡ b (mod p), or nothing if there is none.
     * p is a prime below 2^31, a and b are from 1 to p − 1, and the steps table has a column for each of
     * the m = ⌈√p⌉ steps.
     */
    public static OptionalInt discreteLog(int a, int b, int p, TracedBuckets table, TracedGrid steps, Tracer t) {
        int m = steps.cols();
        t.set("m", m);
        // Baby steps: a^j for j = 0 .. m − 1, each stored with its exponent j.
        int value = 1;
        for (int j = 0; j < m; j++) {
            steps.set(BABY, j, value);
            if (find(table, value) >= 0) {
                steps.mark(BABY, j, "rejected"); // a repeat: the smaller exponent is already stored
            } else {
                table.put(value % table.count(), value, j);
            }
            value = (int) ((long) value * a % p);
        }
        // Giant steps: b · a^(−m·i) for i = 0 .. m − 1. Multiplying by a^(−m) jumps the exponent back by m.
        int factor = (int) powerMod(powerMod(a, p - 2, p), m, p); // a^(−m): by Fermat, a^(p−2) is the inverse of a
        t.set("a^(-m)", factor);
        int gamma = b % p;
        for (int i = 0; i < m; i++) {
            steps.set(GIANT, i, gamma);
            int j = find(table, gamma);
            if (j >= 0) {
                steps.mark(BABY, j, "path");
                steps.mark(GIANT, i, "path");
                int x = i * m + j;
                t.set("x", x);
                t.note(a + "^" + j + " ≡ " + b + " · " + a + "^(-" + m + "·" + i + ") (mod " + p + "), so "
                        + a + "^(" + i + "·" + m + " + " + j + ") ≡ " + b + ": x = " + x);
                return OptionalInt.of(x);
            }
            steps.mark(GIANT, i, "visited");
            gamma = (int) ((long) gamma * factor % p);
        }
        t.note("No giant step meets a baby step: no power of " + a + " is " + b + " modulo " + p);
        return OptionalInt.empty();
    }

    /** m = ⌈√p⌉, the smallest m with m·m ≥ p, so that i·m + j covers every exponent below p. */
    public static int stepsFor(int p) {
        int m = 1;
        while ((long) m * m < p) {
            m++;
        }
        return m;
    }

    public static void run(Json input, Tracer t) {
        t.legend("rejected", "Repeat");
        int a = input.get("a").asInt();
        int b = input.get("b").asInt();
        int p = input.get("p").asInt();
        t.set("a", a);
        t.set("b", b);
        t.set("p", p);
        int m = stepsFor(p);
        TracedBuckets table = t.buckets("baby steps", input.get("buckets").asInt());
        List<String> columns = new ArrayList<>();
        for (int k = 0; k < m; k++) {
            columns.add(String.valueOf(k));
        }
        TracedGrid steps = t.table("steps", List.of("a^j", "b·a^(-m·i)"), columns);
        discreteLog(a, b, p, table, steps, t);
    }
}

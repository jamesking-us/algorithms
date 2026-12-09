// Gray code: list every n-bit code so that neighbours differ in one bit, by reflecting and prefixing.
package topics.recursion;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class GrayCode {
    private GrayCode() {}

    /**
     * Fill the first 2^bits rows of the last {@code bits} columns with the Gray code of that many bits.
     *
     * <p>The code for {@code bits} is the code for {@code bits - 1} with a 0 in front, followed by the same
     * code in reverse order with a 1 in front.
     */
    public static void reflectAndPrefix(TracedGrid codes, Tracer t, int bits) {
        t.enter("gray", "bits", bits);
        if (bits > 0) {
            reflectAndPrefix(codes, t, bits - 1);
            int n = codes.cols() - 2; // the last two columns hold numbers, not bits
            int half = 1 << (bits - 1);
            int low = n - bits + 1; // the columns already filled, low..n-1
            for (int r = half; r < 2 * half; r++) {
                // Reflect: row r is a copy of the row the same distance above the middle line.
                int mirror = 2 * half - 1 - r;
                for (int c = low; c < n; c++) {
                    int bit = codes.get(mirror, c);
                    codes.set(r, c, bit);
                }
            }
            for (int r = 0; r < 2 * half; r++) {
                codes.set(r, n - bits, r < half ? 0 : 1); // prefix: 0 on the old half, 1 on the mirror
            }
        }
        t.exit();
    }

    /** Read each row as a number, compare it with i XOR (i >> 1), and mark the one bit that changed. */
    public static void checkWithFormula(TracedGrid codes) {
        int n = codes.cols() - 2;
        int previous = 0; // the code in the row above
        for (int i = 0; i < codes.rows(); i++) {
            int value = 0;
            for (int c = 0; c < n; c++) {
                int bit = codes.get(i, c);
                value = 2 * value + bit;
            }
            codes.set(i, n, value);
            codes.set(i, n + 1, i ^ (i >> 1));
            if (i > 0) {
                int changed = value ^ previous; // a single bit: the one that differs from the row above
                int column = n - 1;
                while (changed > 1) {
                    changed >>= 1;
                    column--;
                }
                codes.mark(i, column, "path");
            }
            previous = value;
        }
    }

    public static void run(Json input, Tracer t) {
        int n = input.get("bits").asInt();
        List<String> rows = new ArrayList<>();
        for (int i = 0; i < 1 << n; i++) {
            rows.add(String.valueOf(i));
        }
        List<String> cols = new ArrayList<>();
        for (int c = 0; c < n; c++) {
            cols.add("b" + (n - 1 - c));
        }
        cols.add("code"); // the code read as a number
        cols.add("xor"); // and i XOR (i >> 1)
        TracedGrid codes = t.table("codes", rows, cols);
        t.legend("path", "The bit that changed");
        reflectAndPrefix(codes, t, n);
        checkWithFormula(codes);
    }
}

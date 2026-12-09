// Matrix exponentiation: the nth Fibonacci number from the nth power of a 2 × 2 matrix, found by repeated squaring.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class MatrixExponentiation {
    private MatrixExponentiation() {}

    /** The bits of n as they are written in binary: the most significant first. */
    public static int[] binaryDigits(int n) {
        List<Integer> digits = new ArrayList<>();
        digits.add(n % 2);
        n /= 2;
        while (n > 0) {
            digits.add(n % 2);
            n /= 2;
        }
        Collections.reverse(digits);
        return digits.stream().mapToInt(Integer::intValue).toArray();
    }

    /**
     * Write a × b into product, which may be a or b itself: every entry is worked out before any is written.
     * With a modulus of 0 nothing is reduced, and the entries must stay below 2^31.
     */
    public static void multiply(TracedGrid a, TracedGrid b, TracedGrid product, long modulus) {
        long[][] entries = new long[2][2];
        for (int i = 0; i < 2; i++) {
            for (int j = 0; j < 2; j++) {
                long total = 0;
                for (int k = 0; k < 2; k++) { // row i of a times column j of b
                    long left = a.get(i, k);
                    long right = b.get(k, j);
                    total += left * right;
                }
                entries[i][j] = modulus > 0 ? total % modulus : total;
            }
        }
        for (int i = 0; i < 2; i++) {
            for (int j = 0; j < 2; j++) {
                product.set(i, j, (int) entries[i][j]);
            }
        }
    }

    /**
     * Return the nth Fibonacci number, modulo modulus unless it is 0. Without a modulus n must be at most 45.
     * [[1, 1], [1, 0]] to the power n is [[F(n + 1), F(n)], [F(n), F(n - 1)]]: each multiplication by the matrix
     * moves the pair (F(k + 1), F(k)) one step along.
     */
    public static int fibonacci(int n, int modulus, Tracer t) {
        List<String> labels = List.of("0", "1");
        TracedGrid result = t.table("result", labels, labels);
        for (int i = 0; i < 2; i++) {
            for (int j = 0; j < 2; j++) {
                result.set(i, j, i == j ? 1 : 0); // the identity: the matrix to the power 0
            }
        }
        TracedGrid power = t.table("power", labels, labels);
        for (int i = 0; i < 2; i++) {
            for (int j = 0; j < 2; j++) {
                power.set(i, j, i == 1 && j == 1 ? 0 : 1); // the matrix to the power 1, then 2, 4, 8, ...
            }
        }
        int[] digits = binaryDigits(n);
        int count = digits.length;
        List<String> values = new ArrayList<>();
        List<String> places = new ArrayList<>(); // the bit under k is worth 2^k
        for (int i = 0; i < count; i++) {
            values.add(String.valueOf(digits[i]));
            places.add("\"" + (count - 1 - i) + "\"");
        }
        TracedGrid bits = t.grid("bits of n", Json.parse("{\"values\": [[" + String.join(", ", values)
                + "]], \"row_labels\": [\"n\"], \"col_labels\": [" + String.join(", ", places) + "]}"));
        for (int i = count - 1; i >= 0; i--) { // from the least significant bit
            if (bits.get(0, i) == 1) {
                multiply(result, power, result, modulus); // this power of two is part of n
                bits.mark(0, i, "path");
            }
            if (i > 0) { // after the last bit, another square would never be used
                multiply(power, power, power, modulus);
                t.set("power of the matrix", 1L << (count - i));
            }
        }
        int answer = result.get(0, 1);
        result.mark(0, 1, "path");
        t.set("F(n)", answer);
        if (modulus > 0) {
            t.note("F(" + n + ") leaves " + answer + " when divided by " + modulus);
        } else {
            t.note("F(" + n + ") = " + answer);
        }
        return answer;
    }

    public static void run(Json input, Tracer t) {
        int modulus = input.has("modulus") ? input.get("modulus").asInt() : 0;
        fibonacci(input.get("n").asInt(), modulus, t);
    }
}

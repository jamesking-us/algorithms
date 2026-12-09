// Fast exponentiation: raise a number to a large power, modulo m, by squaring instead of multiplying one at a time.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class FastExponentiation {
    private FastExponentiation() {}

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

    /** Return base to the power exponent, modulo modulus. The modulus must be below 2^31. */
    public static int powerMod(int base, int exponent, int modulus, Tracer t) {
        TracedArray bits = t.array("bits", binaryDigits(exponent));
        // Two numbers below 2^31 have a product below 2^62, which 64 bits hold.
        long result = 1 % modulus;
        long square = base % modulus; // the base to the power 1, then 2, 4, 8, ...: squared once for each bit
        int multiplications = 0;
        t.set("result", result);
        t.set("square", square);
        for (int i = bits.size() - 1; i >= 0; i--) { // from the least significant bit
            bits.range("bits left", 0, i);
            if (bits.get(i) == 1) {
                result = result * square % modulus; // this power of two is part of the exponent
                multiplications++;
                bits.mark(i, "path");
                t.set("result", result);
            }
            if (i > 0) { // after the last bit, another square would never be used
                square = square * square % modulus;
                multiplications++;
                t.set("square", square);
            }
        }
        bits.range("bits left", 0, -1);
        t.set("multiplications", multiplications);
        t.note("Multiplying by the base one step at a time would take " + Math.max(exponent - 1, 0) + " multiplications");
        return (int) result;
    }

    public static void run(Json input, Tracer t) {
        powerMod(input.get("base").asInt(), input.get("exponent").asInt(), input.get("modulus").asInt(), t);
    }
}

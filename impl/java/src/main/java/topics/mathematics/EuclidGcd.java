// Euclid's algorithm: the greatest common divisor of two numbers, by taking remainders.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.Tracer;

public final class EuclidGcd {
    private EuclidGcd() {}

    /** Return the largest number that divides both a and b. Neither may be negative. */
    public static int gcd(int a, int b, Tracer t) {
        // The picture: a, then b, then every remainder. Each is the remainder of the two before it.
        int[] numbers = new int[2 + countDivisions(a, b)];
        numbers[0] = a;
        numbers[1] = b;
        TracedArray remainders = t.array("remainders", numbers);
        int i = 1; // remainders[i - 1] is a and remainders[i] is b
        remainders.range("current pair", i - 1, i);
        t.set("a", a);
        t.set("b", b);
        while (b != 0) {
            int remainder = a % b; // whatever divides both a and b divides a % b too, and the other way round
            a = b;
            b = remainder;
            i++;
            remainders.set(i, b);
            remainders.range("current pair", i - 1, i);
            t.set("a", a);
            t.set("b", b);
        }
        remainders.range("current pair", 0, -1);
        remainders.mark(i - 1, "path"); // the last remainder that is not zero
        t.set("gcd", a);
        return a;
    }

    /** How many divisions the algorithm makes for a and b, so that the picture has a place for each remainder. */
    public static int countDivisions(int a, int b) {
        int count = 0;
        while (b != 0) {
            int remainder = a % b;
            a = b;
            b = remainder;
            count++;
        }
        return count;
    }

    public static void run(Json input, Tracer t) {
        gcd(input.get("a").asInt(), input.get("b").asInt(), t);
    }
}

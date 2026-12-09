// The Miller-Rabin primality test: look for a base whose powers prove that n is composite.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedList;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class MillerRabin {
    private MillerRabin() {}

    private static final int[] BASES = {2, 3, 5, 7}; // no composite below 3,215,031,751 fools all four

    /** base to the power exponent, modulo modulus, by repeated squaring. The modulus is from 2 to 2^31 - 1. */
    public static long powerMod(long base, long exponent, long modulus) {
        long result = 1;
        long square = base % modulus;
        while (exponent > 0) {
            if (exponent % 2 == 1) {
                result = result * square % modulus;
            }
            square = square * square % modulus;
            exponent /= 2;
        }
        return result;
    }

    /** Is n prime? n must be below 2^31, so that a product of two remainders fits in 64 bits. */
    public static boolean isPrime(long n, Tracer t) {
        if (n < 2) {
            t.note(n + " is below 2, and the primes start at 2");
            return false;
        }
        if (n % 2 == 0) {
            t.note(n == 2 ? "2 is the only even prime" : n + " is even: 2 divides it");
            return n == 2;
        }

        // Write n - 1 as d times a power of two, with d odd.
        long d = n - 1;
        int s = 0;
        t.set("d", d);
        t.set("s", s);
        while (d % 2 == 0) {
            d /= 2;
            s++;
            t.set("d", d);
            t.set("s", s);
        }
        t.note(n + " − 1 = " + d + " × " + (1L << s) + ", and " + d + " is odd");

        List<Integer> bases = new ArrayList<>();
        List<String> baseLabels = new ArrayList<>();
        List<String> exponents = new ArrayList<>();
        for (int a : BASES) {
            if (a < n) {
                bases.add(a);
                baseLabels.add(String.valueOf(a));
            }
        }
        for (int r = 0; r < s; r++) {
            exponents.add(String.valueOf(d << r)); // d, 2d, 4d, ... up to (n - 1) / 2
        }
        TracedGrid powers = t.table("powers", baseLabels, exponents); // powers[a][e] = a^e mod n
        TracedList witnesses = t.list("witnesses");
        for (int row = 0; row < bases.size(); row++) {
            long x = powerMod(bases.get(row), d, n);
            powers.set(row, 0, (int) x);
            int column = 0;
            boolean passed = x == 1 || x == n - 1;
            while (!passed && column < s - 1) {
                x = x * x % n; // the next power in the row is the square of this one
                column++;
                powers.set(row, column, (int) x);
                passed = x == n - 1;
            }
            if (passed) {
                powers.mark(row, column, "done"); // a prime would do this too: the base says nothing against n
            } else {
                powers.mark(row, column, "rejected"); // no prime leaves such a row: n is composite
                witnesses.append(bases.get(row));
            }
        }

        boolean prime = witnesses.size() == 0;
        t.set("prime", prime ? "yes" : "no");
        if (prime) {
            t.note("No base is a witness, and no composite below 3,215,031,751 fools all of 2, 3, 5 and 7: " + n
                    + " is prime");
        } else {
            t.note("One witness is proof enough: " + n + " is composite");
        }
        return prime;
    }

    public static void run(Json input, Tracer t) {
        isPrime(input.get("n").asLong(), t);
    }
}

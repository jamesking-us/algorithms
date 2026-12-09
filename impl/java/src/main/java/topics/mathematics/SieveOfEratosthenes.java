// Sieve of Eratosthenes: find every prime up to n by crossing out the multiples of each prime.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class SieveOfEratosthenes {
    private SieveOfEratosthenes() {}

    /** Return the primes up to n. The table shows 1..n in reading order, with 1 left blank. */
    public static List<Integer> primes(TracedGrid numbers, Tracer t, int n) {
        boolean[] crossedOut = new boolean[n + 1];
        List<Integer> primes = new ArrayList<>();
        for (int p = 2; p <= n; p++) {
            if (crossedOut[p]) {
                continue; // p is a multiple of a smaller prime
            }
            primes.add(p);
            t.set("p", p);
            numbers.markCell(p - 1, "done"); // nothing smaller divides p: it is prime
            for (long multiple = (long) p * p; multiple <= n; multiple += p) { // smaller multiples have a smaller prime factor
                crossedOut[(int) multiple] = true;
                numbers.markCell((int) multiple - 1, "rejected");
            }
        }
        return primes;
    }

    public static void run(Json input, Tracer t) {
        primes(t.grid("numbers", input.get("numbers")), t, input.get("n").asInt());
    }
}

// Euler's totient: φ(n) counts the numbers from 1 to n that share no factor with n. Found for one number from its
// prime factors, and for every number up to a limit by a sieve that applies the same formula to all of them at once.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class EulerTotient {
    private EulerTotient() {}

    private static final int PRIME = 0, POWER = 1, PHI = 2; // the columns of the factor table
    private static final int WIDTH = 10; // numbers per row of the sieve table, so that k sits in row k / 10, column k % 10

    /** How many different primes divide n, so that the factor table has a row for each. */
    public static int countPrimeFactors(int n) {
        int count = 0;
        for (long p = 2; p * p <= n; p++) {
            if (n % p == 0) {
                count++;
                while (n % p == 0) {
                    n /= (int) p;
                }
            }
        }
        return count + (n > 1 ? 1 : 0);
    }

    /**
     * Return φ(n) from the prime factors of n, found by trial division: φ(n) = n · (1 - 1/p) for each prime p dividing n.
     * n must be from 1 to 2^31 - 1.
     */
    public static int totient(int n, Tracer t) {
        int rows = countPrimeFactors(n);
        List<String> rowLabels = new ArrayList<>(List.of("start"));
        for (int i = 0; i < rows; i++) {
            rowLabels.add(String.valueOf(i + 1));
        }
        TracedGrid table = t.table("factors of " + n, rowLabels, List.of("p", "power", "φ"));
        int phi = n; // start from all n numbers, then strike out the multiples of each prime factor in turn
        table.set(0, PHI, phi);
        int row = 0;
        int rest = n; // what is left of n once the primes found so far are divided out
        // p * p is computed in 64 bits: for a prime rest near 2^31, p passes 46340 and p * p passes 2^31.
        for (long p = 2; p * p <= rest; p++) { // a composite rest has a prime factor no larger than its square root
            int prime = (int) p;
            if (rest % prime == 0) {
                int power = 0;
                while (rest % prime == 0) {
                    rest /= prime;
                    power++;
                }
                phi = phi / prime * (prime - 1); // one number in every p is a multiple of p: keep the other p - 1
                row++;
                table.set(row, PRIME, prime);
                table.set(row, POWER, power);
                table.set(row, PHI, phi);
            }
        }
        if (rest > 1) { // what is left has no factor up to its square root: it is a prime
            phi = phi / rest * (rest - 1);
            row++;
            table.set(row, PRIME, rest);
            table.set(row, POWER, 1);
            table.set(row, PHI, phi);
        }
        table.mark(row, PHI, "path");
        t.note("φ(" + n + ") = " + phi + ": that many numbers from 1 to " + n + " share no factor with it");
        return phi;
    }

    /** The numbers 0..n, ten to a row, as the starting values phi[k] = k; 0, which has no φ, is left blank. */
    public static Json sieveTable(int n) {
        List<String> numbers = new ArrayList<>();
        for (int k = 0; k <= n; k++) {
            numbers.add(k >= 1 ? String.valueOf(k) : "null");
        }
        while (numbers.size() % WIDTH != 0) {
            numbers.add("null");
        }
        List<String> rows = new ArrayList<>();
        List<String> rowLabels = new ArrayList<>();
        for (int k = 0; k < numbers.size(); k += WIDTH) {
            rows.add("[" + String.join(", ", numbers.subList(k, k + WIDTH)) + "]");
            rowLabels.add("\"" + k + "\"");
        }
        List<String> colLabels = new ArrayList<>();
        for (int c = 0; c < WIDTH; c++) {
            colLabels.add("\"+" + c + "\"");
        }
        return Json.parse("{\"values\": [" + String.join(", ", rows) + "], \"row_labels\": ["
                + String.join(", ", rowLabels) + "], \"col_labels\": [" + String.join(", ", colLabels) + "]}");
    }

    /** Turn phi[k] = k into φ(k) for every k up to n: each prime p multiplies all of its multiples by (1 - 1/p). */
    public static void totientSieve(TracedGrid phi, int n, Tracer t) {
        for (int p = 2; p <= n; p++) {
            if (phi.get(phi.row(p), phi.col(p)) != p) {
                continue; // a smaller prime has already changed it, so p is not prime
            }
            t.set("p", p);
            phi.markCell(p, "done"); // untouched by every smaller prime: p is prime
            for (int multiple = p; multiple <= n; multiple += p) {
                int value = phi.get(phi.row(multiple), phi.col(multiple));
                phi.setCell(multiple, value / p * (p - 1)); // exact: only smaller primes have divided it, so p still does
            }
        }
        t.set("p", null);
    }

    public static void run(Json input, Tracer t) {
        int number = input.get("number").asInt();
        totient(number, t);
        int n = input.get("n").asInt();
        TracedGrid phi = t.grid("phi", sieveTable(n));
        t.note("Now every number up to " + n + " at once: phi[k] starts at k, found at row label + column label");
        totientSieve(phi, n, t);
        if (number <= n) {
            phi.markCell(number, "target");
            int value = phi.get(phi.row(number), phi.col(number));
            t.note("The sieve agrees: phi[" + number + "] = " + value);
        }
    }
}

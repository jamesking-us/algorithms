// Linear sieve (Euler's sieve): find every prime up to n, crossing out each composite exactly once.
//
// Every composite c is p·i for exactly one pair in which p is the smallest prime factor of c. The sieve
// visits each i in turn and crosses out p·i for the primes p found so far, stopping at the first p that
// divides i: beyond it, p·i would have a smaller prime factor than p, and some other i will cross it out.
// Each number's smallest prime factor is recorded on the way.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class LinearSieve {
    private LinearSieve() {}

    /**
     * Return the primes up to n. Both tables show 1..n in reading order, with 1 left blank; factors
     * receives the smallest prime factor of every number, and primes fills from the left.
     */
    public static List<Integer> linearSieve(TracedGrid numbers, TracedGrid factors, TracedArray primes, Tracer t, int n) {
        int[] smallest = new int[n + 1]; // 0: not crossed out yet
        int found = 0;
        int crossings = 0;
        for (int i = 2; i <= n; i++) {
            if (smallest[i] == 0) { // nothing crossed i out: it is prime
                smallest[i] = i;
                numbers.markCell(i - 1, "done");
                factors.setCell(i - 1, i);
                primes.set(found, i);
                found++;
            }
            numbers.markCell(i - 1, "active");
            int stoppedAt = -1;
            for (int k = 0; k < found; k++) {
                int p = primes.get(k);
                if (p * i > n) {
                    break; // every later product is larger still
                }
                smallest[p * i] = p; // p is no larger than the smallest prime factor of i, so it is that of p·i
                crossings++;
                numbers.markCell(p * i - 1, "rejected");
                factors.setCell(p * i - 1, p);
                if (i % p == 0) {
                    stoppedAt = k;
                    primes.mark(k, "pivot");
                    break; // a larger prime q would give q·i, whose smallest factor is p, not q
                }
            }
            if (stoppedAt >= 0) {
                primes.mark(stoppedAt, "idle");
            }
            numbers.markCell(i - 1, smallest[i] == i ? "done" : "rejected");
        }
        t.note(found + " primes, and " + crossings + " crossings for the " + (n - 1 - found)
                + " composites: each crossed out once");
        List<Integer> result = new ArrayList<>();
        for (int k = 0; k < found; k++) {
            result.add(primes.peek(k));
        }
        return result;
    }

    /** For comparison: run the sieve of Eratosthenes, counting in times how often each number is crossed out. */
    public static int eratosthenesCrossings(TracedGrid times, Tracer t, int n) {
        int[] crossed = new int[n + 1];
        int total = 0;
        for (int p = 2; p <= n; p++) {
            if (crossed[p] > 0) {
                continue;
            }
            t.set("p", p);
            for (int multiple = p * p; multiple <= n; multiple += p) { // every prime crosses out all its multiples
                crossed[multiple]++;
                total++;
                times.setCell(multiple - 1, crossed[multiple]);
                if (crossed[multiple] > 1) {
                    times.markCell(multiple - 1, "frontier"); // crossed out again
                }
            }
        }
        t.note("Eratosthenes crosses out " + total + " times: numbers with several prime factors are hit once by each");
        return total;
    }

    /** How many primes there are up to n, so that the primes array has a slot for each. */
    public static int primeCount(int n) {
        boolean[] composite = new boolean[n + 1];
        int count = 0;
        for (int i = 2; i <= n; i++) {
            if (!composite[i]) {
                count++;
                for (int multiple = i * i; multiple <= n; multiple += i) {
                    composite[multiple] = true;
                }
            }
        }
        return count;
    }

    /** 1..n in rows of the given width, with 1 left blank, as JSON. */
    private static String layout(int n, int columns) {
        List<String> rows = new ArrayList<>();
        for (int start = 1; start <= n; start += columns) {
            List<String> row = new ArrayList<>();
            for (int value = start; value < start + columns; value++) {
                row.add(value > 1 && value <= n ? String.valueOf(value) : "null");
            }
            rows.add("[" + String.join(", ", row) + "]");
        }
        return "[" + String.join(", ", rows) + "]";
    }

    public static void run(Json input, Tracer t) {
        t.legend("pivot", "Divides i");
        int n = input.get("n").asInt();
        int columns = input.get("columns").asInt();
        TracedGrid numbers = t.grid("numbers", Json.parse("{\"values\": " + layout(n, columns) + "}"));
        List<String> rowLabels = new ArrayList<>();
        for (int r = 0; r < (n + columns - 1) / columns; r++) {
            rowLabels.add(String.valueOf(r * columns));
        }
        List<String> colLabels = new ArrayList<>();
        for (int c = 0; c < columns; c++) {
            colLabels.add(String.valueOf(c + 1)); // the number in a cell is its row label plus its column label
        }
        TracedGrid factors = t.table("smallest factor", rowLabels, colLabels);
        TracedArray primes = t.array("primes", new int[primeCount(n)]);
        primes.extent(0, primes.size());
        linearSieve(numbers, factors, primes, t, n);
        if (input.has("compare") && input.get("compare").asBoolean()) {
            t.legend("frontier", "Crossed again");
            TracedGrid times = t.table("Eratosthenes crossings", rowLabels, colLabels);
            eratosthenesCrossings(times, t, n);
        }
    }
}

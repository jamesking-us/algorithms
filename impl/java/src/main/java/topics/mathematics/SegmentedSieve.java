// Segmented sieve: find the primes from low to high one block at a time, crossing out multiples of the primes up to √high.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class SegmentedSieve {
    private SegmentedSieve() {}

    /** The largest r with r·r <= n, by Newton's method in whole numbers. No floating point, so no rounding error. */
    public static int integerSquareRoot(int n) {
        if (n < 2) {
            return n;
        }
        long x = n;
        long y = (x + 1) / 2;
        while (y < x) { // each step comes down towards √n and stops at the first estimate that does not decrease
            x = y;
            y = (x + n / x) / 2;
        }
        return (int) x;
    }

    /** The numbers first..last in reading order, `width` to a row; 0 and 1, which are not prime, are left blank. */
    public static Json numberTable(int first, int last, int width) {
        List<String> numbers = new ArrayList<>();
        for (long k = first; k <= last; k++) {
            numbers.add(k >= 2 ? String.valueOf(k) : "null");
        }
        while (numbers.size() % width != 0) {
            numbers.add("null");
        }
        List<String> rows = new ArrayList<>();
        for (int k = 0; k < numbers.size(); k += width) {
            rows.add("[" + String.join(", ", numbers.subList(k, k + width)) + "]");
        }
        return Json.parse("{\"values\": [" + String.join(", ", rows) + "]}");
    }

    /** The primes up to limit, by the ordinary sieve of Eratosthenes. */
    public static List<Integer> basePrimes(int limit, Tracer t) {
        int shown = Math.max(limit, 1); // the table has at least one cell, for 1
        TracedGrid base = t.grid("base", numberTable(1, shown, Math.min(shown, 10)));
        boolean[] crossedOut = new boolean[limit + 1];
        List<Integer> primes = new ArrayList<>();
        for (int p = 2; p <= limit; p++) {
            if (crossedOut[p]) {
                continue;
            }
            primes.add(p);
            base.markCell(p - 1, "done");
            for (int multiple = p * p; multiple <= limit; multiple += p) {
                crossedOut[multiple] = true;
                base.markCell(multiple - 1, "rejected");
            }
        }
        return primes;
    }

    /** Return the primes from low to high, sieving `block` numbers at a time. 0 <= low <= high < 2^31. */
    public static List<Integer> segmentedSieve(int low, int high, int block, Tracer t) {
        int limit = integerSquareRoot(high); // a composite up to high has a prime factor no larger than this
        t.set("√high", limit);
        List<Integer> primes = basePrimes(limit, t);
        TracedGrid segments = t.grid("segments", numberTable(low, high, block));
        List<Integer> found = new ArrayList<>();
        // Positions are 64-bit: near 2^31, lo + block and the multiples of p would overflow an int.
        for (long lo = low; lo <= high; lo += block) {
            long hi = Math.min(lo + block - 1, high);
            t.enter("segment", "lo", lo, "hi", hi);
            boolean[] crossedOut = new boolean[(int) (hi - lo + 1)]; // memory for one block only
            for (int p : primes) {
                if ((long) p * p > hi) {
                    break; // this prime, and every later one, has no composite multiple to cross out here
                }
                long first = Math.max((long) p * p, (lo + p - 1) / p * p); // the first multiple of p in the block, but never p itself
                t.set("p", p);
                t.set("first multiple", first);
                for (long multiple = first; multiple <= hi; multiple += p) {
                    crossedOut[(int) (multiple - lo)] = true;
                    segments.markCell((int) (multiple - low), "rejected");
                }
            }
            for (long k = lo; k <= hi; k++) {
                if (k >= 2 && !crossedOut[(int) (k - lo)]) {
                    found.add((int) k);
                    segments.markCell((int) (k - low), "done");
                }
            }
            t.set("p", null);
            t.set("first multiple", null);
            t.exit();
        }
        t.note(found.size() + " primes from " + low + " to " + high + ", using " + primes.size() + " base primes and "
                + block + " flags at a time");
        return found;
    }

    public static void run(Json input, Tracer t) {
        segmentedSieve(input.get("low").asInt(), input.get("high").asInt(), input.get("block").asInt(), t);
    }
}

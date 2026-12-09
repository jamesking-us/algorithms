// Chinese remainder theorem: find x from its remainders, combining the congruences x ≡ a (mod m) two at a time.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.Optional;

public final class ChineseRemainderTheorem {
    private ChineseRemainderTheorem() {}

    private static final int A = 0, M = 1, CHECK = 2; // the columns of the congruence table
    private static final int X = 0, MODULUS = 1, GCD = 2, INVERSE = 3, K = 4; // the columns of the table of combined congruences

    /** A congruence x ≡ a (mod m), or a solution x with its modulus m. */
    public record Congruence(int a, int m) {}

    /** The greatest common divisor g of a and b, with a·x + b·y = g. */
    public record Bezout(long g, long x, long y) {}

    /** Extended Euclid (its own topic). */
    public static Bezout extendedGcd(long a, long b) {
        long oldR = a, r = b;
        long oldX = 1, x = 0;
        long oldY = 0, y = 1;
        while (r != 0) {
            long q = oldR / r;
            long nextR = oldR - q * r;
            oldR = r;
            r = nextR;
            long nextX = oldX - q * x;
            oldX = x;
            x = nextX;
            long nextY = oldY - q * y;
            oldY = y;
            y = nextY;
        }
        return new Bezout(oldR, oldX, oldY);
    }

    /** The remainder of a divided by m, from 0 to m - 1 even when a is negative. */
    public static long floorMod(long a, long m) {
        return (a % m + m) % m;
    }

    /**
     * Return x and M: every number ≡ x (mod M) satisfies all the congruences x ≡ a (mod m), or nothing if none does.
     * Each congruence has 0 <= a < m. The least common multiple of the moduli must be below 2^31.
     */
    public static Optional<Congruence> chineseRemainder(List<Congruence> congruences, Tracer t) {
        int count = congruences.size();
        List<String> rowLabels = new ArrayList<>();
        for (int i = 0; i < count; i++) {
            rowLabels.add(String.valueOf(i + 1));
        }
        TracedGrid table = t.table("congruences", rowLabels, List.of("a", "m", "x mod m"));
        for (int i = 0; i < count; i++) {
            table.set(i, A, congruences.get(i).a());
            table.set(i, M, congruences.get(i).m());
        }
        List<String> stepLabels = new ArrayList<>(List.of("1"));
        for (int i = 1; i < count; i++) {
            stepLabels.add("1 to " + (i + 1));
        }
        TracedGrid steps = t.table("combined", stepLabels, List.of("x", "M", "g", "inverse", "k"));
        long x = table.get(0, A); // the first congruence on its own: x ≡ a (mod m)
        long modulus = table.get(0, M);
        steps.set(0, X, (int) x);
        steps.set(0, MODULUS, (int) modulus);
        for (int i = 1; i < count; i++) {
            long a = table.get(i, A);
            long m = table.get(i, M);
            // Every solution so far is x + modulus·k. Find the k with x + modulus·k ≡ a (mod m), i.e. modulus·k ≡ a − x.
            Bezout found = extendedGcd(modulus, m); // modulus·u + m·v = g
            long g = found.g();
            steps.set(i, GCD, (int) g);
            long difference = a - x;
            if (difference % g != 0) {
                // modulus·k − (a − x) is a multiple of m, so g, which divides both modulus and m, must divide a − x.
                steps.mark(i, GCD, "rejected");
                t.note(g + " divides both moduli but not " + a + " − " + x + " = " + difference + ": no number satisfies them all");
                return Optional.empty();
            }
            long step = m / g; // k only matters modulo m / g
            long inverse = floorMod(found.x(), step); // (modulus / g)·u ≡ 1 (mod m / g)
            steps.set(i, INVERSE, (int) inverse);
            long k = floorMod(difference / g, step) * inverse % step;
            steps.set(i, K, (int) k);
            x = x + modulus * k;
            modulus = modulus / g * m; // the least common multiple of the moduli so far
            steps.set(i, X, (int) x);
            steps.set(i, MODULUS, (int) modulus);
            t.note("x = " + x + " works for congruences 1 to " + (i + 1)
                    + ", and so does every number that differs from it by a multiple of " + modulus);
        }
        steps.mark(count - 1, X, "path");
        steps.mark(count - 1, MODULUS, "path");
        for (int i = 0; i < count; i++) { // check: divide x by each modulus
            int m = table.get(i, M);
            table.set(i, CHECK, (int) (x % m));
            table.mark(i, CHECK, "done");
        }
        return Optional.of(new Congruence((int) x, (int) modulus));
    }

    public static void run(Json input, Tracer t) {
        List<Congruence> congruences = new ArrayList<>();
        for (Json pair : input.get("congruences").asList()) {
            congruences.add(new Congruence(pair.get(0).asInt(), pair.get(1).asInt()));
        }
        chineseRemainder(congruences, t);
    }
}

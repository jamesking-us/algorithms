// Extended Euclid: the greatest common divisor of a and b, and whole numbers x and y with a·x + b·y equal to it.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.OptionalInt;

public final class ExtendedEuclid {
    private ExtendedEuclid() {}

    private static final int Q = 0, R = 1, X = 2, Y = 3; // the columns of the table

    /** The greatest common divisor g of a and b, with coefficients that make it: a·x + b·y = g. */
    public record Bezout(int g, int x, int y) {}

    /**
     * Return g, x and y where g is the greatest common divisor of a and b, and a·x + b·y = g.
     * Neither number may be negative, and both must be below 2^30.
     */
    public static Bezout extendedGcd(int a, int b, Tracer t) {
        int rows = countDivisions(a, b) + 2;
        List<String> rowLabels = new ArrayList<>();
        for (int k = 0; k < rows; k++) {
            rowLabels.add(String.valueOf(k));
        }
        TracedGrid table = t.table("table", rowLabels, List.of("q", "r", "x", "y"));
        // Every row keeps r = a·x + b·y true. The first two rows say so for a and b themselves.
        int oldR = a, oldX = 1, oldY = 0;
        table.set(0, R, oldR);
        table.set(0, X, oldX);
        table.set(0, Y, oldY);
        int r = b, x = 0, y = 1;
        table.set(1, R, r);
        table.set(1, X, x);
        table.set(1, Y, y);

        int i = 1; // the row that holds r, x and y
        while (r != 0) {
            int q = oldR / r;
            // The next row is the row before, minus q times this row. The equation stays true.
            int nextR = oldR - q * r;
            oldR = r;
            r = nextR;
            int nextX = oldX - q * x;
            oldX = x;
            x = nextX;
            int nextY = oldY - q * y;
            oldY = y;
            y = nextY;
            i++;
            table.set(i, Q, q);
            table.set(i, R, r);
            table.set(i, X, x);
            table.set(i, Y, y);
        }

        // The last row whose remainder is not zero holds the answer.
        table.mark(i - 1, R, "path");
        table.mark(i - 1, X, "path");
        table.mark(i - 1, Y, "path");
        t.note(a + " × " + oldX + " + " + b + " × " + oldY + " = " + oldR);
        return new Bezout(oldR, oldX, oldY);
    }

    /** Return the number below modulus that gives 1 when multiplied by a, modulo modulus, or nothing if there is none. */
    public static OptionalInt modularInverse(int a, int modulus, Tracer t) {
        Bezout found = extendedGcd(modulus, a, t);
        if (found.g() != 1) {
            t.note(a + " and " + modulus + " share the factor " + found.g() + ", so " + a + " has no inverse modulo " + modulus);
            return OptionalInt.empty();
        }
        // modulus·x + a·y = 1, and modulo the modulus the first term vanishes: a·y = 1.
        int inverse = Math.floorMod(found.y(), modulus); // y may be negative: bring it into the range 0 to modulus - 1
        t.set("inverse", inverse);
        t.note(a + " × " + inverse + " leaves 1 when divided by " + modulus + ": " + inverse + " is the inverse of " + a
                + " modulo " + modulus);
        return OptionalInt.of(inverse);
    }

    /** How many divisions Euclid's algorithm makes for a and b, so that the table has a row for each. */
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
        int a = input.get("a").asInt();
        if (input.has("modulus")) {
            modularInverse(a, input.get("modulus").asInt(), t);
        } else {
            extendedGcd(a, input.get("b").asInt(), t);
        }
    }
}

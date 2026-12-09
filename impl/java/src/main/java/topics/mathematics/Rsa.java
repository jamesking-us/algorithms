// RSA, small enough to follow: make a key from two primes, then encrypt, decrypt and sign by raising numbers to powers modulo n.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class Rsa {
    private Rsa() {}

    private static final int P = 0, Q = 1, N = 2, PHI = 3, E = 4, D = 5; // the columns of the key
    private static final int QUOTIENT = 0, REMAINDER = 1, MULTIPLE = 2; // the columns of the Euclid table

    /** A key: the public key is n and e; the private key is n and d. */
    public record Key(TracedGrid table, int n, int e, int d) {}

    public static int gcd(int a, int b) {
        while (b != 0) {
            int r = a % b;
            a = b;
            b = r;
        }
        return a;
    }

    /** How many divisions Euclid's algorithm makes for a and b, so that the table has a row for each. */
    public static int countDivisions(int a, int b) {
        int count = 0;
        while (b != 0) {
            int r = a % b;
            a = b;
            b = r;
            count++;
        }
        return count;
    }

    /**
     * Return the d below phi with e·d leaving 1 when divided by phi, by the extended Euclidean algorithm.
     * e and phi must share no factor. Only the multiple of e is kept: every row has r ≡ e·y, modulo phi.
     */
    public static int inverse(int e, int phi, Tracer t) {
        int rows = countDivisions(phi, e) + 2;
        List<String> rowLabels = new ArrayList<>();
        for (int i = 0; i < rows; i++) {
            rowLabels.add(String.valueOf(i));
        }
        TracedGrid table = t.table("euclid", rowLabels, List.of("q", "r", "y"));
        int oldR = phi, oldY = 0; // phi ≡ e·0
        table.set(0, REMAINDER, oldR);
        table.set(0, MULTIPLE, oldY);
        int r = e, y = 1; // e ≡ e·1
        table.set(1, REMAINDER, r);
        table.set(1, MULTIPLE, y);
        int i = 1; // the row that holds r and y
        while (r != 0) {
            int q = oldR / r;
            // The row before, minus q times this row: the congruence stays true.
            int nextR = oldR - q * r;
            oldR = r;
            r = nextR;
            int nextY = oldY - q * y;
            oldY = y;
            y = nextY;
            i++;
            table.set(i, QUOTIENT, q);
            table.set(i, REMAINDER, r);
            table.set(i, MULTIPLE, y);
        }
        // The last remainder before 0 is the common divisor, 1, so 1 ≡ e·oldY.
        table.mark(i - 1, REMAINDER, "path");
        table.mark(i - 1, MULTIPLE, "path");
        int d = oldY;
        if (d < 0) {
            d += phi; // the same number modulo phi, brought into the range 0 to phi - 1
        }
        t.note(e + " × " + d + " leaves 1 when divided by " + phi + ": d = " + d);
        return d;
    }

    /**
     * Make a key. p and q must be different odd primes with a product below 2^31. If e shares a
     * factor with (p - 1)(q - 1), the next odd numbers are tried.
     */
    public static Key makeKey(int p, int q, int e, Tracer t) {
        TracedGrid key = t.table("key", List.of("key"), List.of("p", "q", "n", "φ", "e", "d"));
        key.set(0, P, p);
        key.set(0, Q, q);
        int n = p * q;
        key.set(0, N, n);
        int phi = (p - 1) * (q - 1); // how many numbers below n share no factor with n
        key.set(0, PHI, phi);
        t.note("For every m below n and every k, m to the power k·" + phi + " + 1 leaves m when divided by n");
        int common = gcd(e, phi);
        while (common != 1) {
            t.note(e + " and " + phi + " share the factor " + common + ", so " + e + " has no inverse modulo " + phi
                    + ": try " + (e + 2));
            e += 2;
            common = gcd(e, phi);
        }
        key.set(0, E, e);
        int d = inverse(e, phi, t);
        key.set(0, D, d);
        // e·d = k·phi + 1, so raising to e and then to d gives back what was there.
        for (int column : new int[] {N, E}) {
            key.mark(0, column, "done");
        }
        key.mark(0, D, "path");
        t.note("Publish n = " + n + " and e = " + e + "; keep d secret. Without p and q, finding d means factoring n");
        return new Key(key, n, e, d);
    }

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
     * Return base to the power exponent, modulo modulus, squaring once for each bit of the exponent.
     * The modulus must be below 2^31, so that every product is below 2^62.
     */
    public static int powerMod(int base, int exponent, int modulus, String name, Tracer t) {
        int[] digits = binaryDigits(exponent);
        List<String> values = new ArrayList<>();
        List<String> places = new ArrayList<>(); // the bit under k is worth 2^k
        for (int i = 0; i < digits.length; i++) {
            values.add(String.valueOf(digits[i]));
            places.add("\"" + (digits.length - 1 - i) + "\"");
        }
        TracedGrid bits = t.grid("bits of " + name, Json.parse("{\"values\": [[" + String.join(", ", values)
                + "]], \"row_labels\": [\"" + name + "\"], \"col_labels\": [" + String.join(", ", places) + "]}"));
        long result = 1 % modulus;
        long square = base % modulus; // the base to the power 1, then 2, 4, 8, ...
        t.set("result", result);
        t.set("square", square);
        for (int i = digits.length - 1; i >= 0; i--) { // from the least significant bit
            if (bits.get(0, i) == 1) {
                result = result * square % modulus; // this power of two is part of the exponent
                bits.mark(0, i, "path");
                t.set("result", result);
            }
            if (i > 0) { // after the last bit, another square would never be used
                square = square * square % modulus;
                t.set("square", square);
            }
        }
        t.set("square", null);
        t.set("result", null);
        return (int) result;
    }

    public static void run(Json input, Tracer t) {
        Key key = makeKey(input.get("p").asInt(), input.get("q").asInt(), input.get("e").asInt(), t);
        if (input.has("message")) {
            int message = input.get("message").asInt();
            t.set("message", message);
            t.note("Encrypt " + message + ": raise it to the power e = " + key.e() + ", modulo n. Anyone with the public key can");
            key.table().get(0, E);
            int cipher = powerMod(message, key.e(), key.n(), "e", t);
            t.set("ciphertext", cipher);
            t.note("Decrypt " + cipher + ": raise it to the power d = " + key.d() + ", modulo n. Only the holder of d can");
            key.table().get(0, D);
            int plain = powerMod(cipher, key.d(), key.n(), "d", t);
            t.set("decrypted", plain);
            t.note(message + " to the power e·d is " + plain + " again, modulo n: the message is back");
        } else {
            int digest = input.get("digest").asInt();
            t.set("digest", digest);
            t.note("Sign " + digest + ": raise it to the power d = " + key.d() + ", modulo n. Only the holder of d can");
            key.table().get(0, D);
            int signature = powerMod(digest, key.d(), key.n(), "d", t);
            t.set("signature", signature);
            t.note("Check " + signature + ": raise it to the power e = " + key.e() + ", modulo n. Anyone with the public key can");
            key.table().get(0, E);
            int check = powerMod(signature, key.e(), key.n(), "e", t);
            t.set("checked", check);
            if (check == digest) {
                t.note("The check gives " + digest + " back: the signature was made with d");
            } else {
                t.note("The check gives " + check + ", not " + digest + ": the signature is not valid");
            }
        }
    }
}

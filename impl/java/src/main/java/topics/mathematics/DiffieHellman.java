// Diffie-Hellman key exchange, small enough to follow: two people agree on a secret number while everything they send is overheard.
package topics.mathematics;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class DiffieHellman {
    private DiffieHellman() {}

    private static final int P = 0, G = 1, A = 2, B = 3; // the columns of the public table: what an eavesdropper sees
    private static final int SECRET = 0, SENDS = 1, RECEIVES = 2, SHARED = 3; // the columns of the parties table
    private static final int ALICE = 0, BOB = 1; // its rows

    /** The table of what was sent in the open, and the shared secret. */
    public record Exchange(TracedGrid open, int secret) {}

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

    /** A table of the bits of an exponent, the most significant on the left. */
    public static TracedGrid bitsOf(int exponent, String name, Tracer t) {
        int[] digits = binaryDigits(exponent);
        List<String> values = new ArrayList<>();
        List<String> places = new ArrayList<>(); // the bit under k is worth 2^k
        for (int i = 0; i < digits.length; i++) {
            values.add(String.valueOf(digits[i]));
            places.add("\"" + (digits.length - 1 - i) + "\"");
        }
        return t.grid("bits of " + name, Json.parse("{\"values\": [[" + String.join(", ", values)
                + "]], \"row_labels\": [\"" + name + "\"], \"col_labels\": [" + String.join(", ", places) + "]}"));
    }

    /**
     * Return base to the power whose bits are in the table, modulo modulus, squaring once for each bit.
     * The modulus must be below 2^31, so that every product is below 2^62.
     */
    public static int powerMod(int base, TracedGrid bits, int modulus, Tracer t) {
        int count = bits.cols();
        for (int i = 0; i < count; i++) {
            if (bits.value(0, i) == 1) {
                bits.mark(0, i, "idle"); // clear the marks left by an earlier use of the same exponent
            }
        }
        long result = 1 % modulus;
        long square = base % modulus; // the base to the power 1, then 2, 4, 8, ...
        t.set("result", result);
        t.set("square", square);
        for (int i = count - 1; i >= 0; i--) { // from the least significant bit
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

    /**
     * Run the exchange. p is a prime below 2^31, g a number from 2 to p - 1, and a and b the secret exponents,
     * from 1 to p - 2.
     */
    public static Exchange exchange(int p, int g, int a, int b, Tracer t) {
        TracedGrid open = t.table("public", List.of("sent"), List.of("p", "g", "A", "B"));
        open.set(0, P, p);
        open.set(0, G, g);
        TracedGrid parties = t.table("parties", List.of("Alice", "Bob"), List.of("secret", "sends", "receives", "shared"));
        parties.set(ALICE, SECRET, a);
        parties.set(BOB, SECRET, b);
        TracedGrid bitsA = bitsOf(a, "a", t);
        TracedGrid bitsB = bitsOf(b, "b", t);

        t.note("Alice sends A = g^a mod p. Working back from A to a is the discrete logarithm problem");
        int aPublic = powerMod(g, bitsA, p, t);
        parties.set(ALICE, SENDS, aPublic);
        open.set(0, A, aPublic);
        t.note("Bob sends B = g^b mod p");
        int bPublic = powerMod(g, bitsB, p, t);
        parties.set(BOB, SENDS, bPublic);
        open.set(0, B, bPublic);

        parties.set(ALICE, RECEIVES, bPublic);
        parties.set(BOB, RECEIVES, aPublic);
        t.note("Alice raises B to her secret a: (g^b)^a = g^(a·b)");
        int aliceSecret = powerMod(bPublic, bitsA, p, t);
        parties.set(ALICE, SHARED, aliceSecret);
        t.note("Bob raises A to his secret b: (g^a)^b = g^(a·b), the same number");
        int bobSecret = powerMod(aPublic, bitsB, p, t);
        parties.set(BOB, SHARED, bobSecret);
        parties.mark(ALICE, SHARED, "path");
        parties.mark(BOB, SHARED, "path");
        return new Exchange(open, aliceSecret);
    }

    /** Find the shared secret from the public numbers alone, by trying every exponent x until g^x = A. Only for a small p. */
    public static int eavesdrop(TracedGrid open, Tracer t) {
        int p = open.get(0, P);
        int g = open.get(0, G);
        int aPublic = open.get(0, A);
        t.note("An eavesdropper has p, g, A and B. Try g^x for x = 1, 2, 3, ... until it equals A = " + aPublic);
        List<String> exponents = new ArrayList<>();
        for (int x = 1; x < p; x++) {
            exponents.add(String.valueOf(x));
        }
        TracedGrid tries = t.table("g^x", List.of("g^x"), exponents);
        long value = 1;
        int x = 0;
        while (true) { // A is a power of g, and g^(p - 1) = 1, so this stops by x = p - 1
            x++;
            value = value * g % p;
            tries.set(0, x - 1, (int) value);
            if (value == aPublic) {
                break;
            }
        }
        tries.mark(0, x - 1, "target");
        t.note("g^" + x + " = A, so " + x + " does the work of Alice's secret: raise B to it");
        int bPublic = open.get(0, B);
        TracedGrid bitsX = bitsOf(x, "x", t);
        int secret = powerMod(bPublic, bitsX, p, t);
        t.set("overheard secret", secret);
        return secret;
    }

    public static void run(Json input, Tracer t) {
        Exchange done = exchange(input.get("p").asInt(), input.get("g").asInt(), input.get("a").asInt(),
                input.get("b").asInt(), t);
        if (input.has("eavesdrop") && input.get("eavesdrop").asBoolean()) {
            eavesdrop(done.open(), t);
        }
    }
}

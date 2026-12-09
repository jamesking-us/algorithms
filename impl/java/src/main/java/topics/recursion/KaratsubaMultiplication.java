// Karatsuba multiplication: multiply two long numbers with three half-length products instead of four.
package topics.recursion;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;

/** One multiplication, drawn as the tree of the calls it makes. */
public final class KaratsubaMultiplication {
    private final Tracer t;
    private final TracedNodes calls;
    private int multiplications; // how many products of two single digits have been needed

    public KaratsubaMultiplication(Tracer t) {
        this.t = t;
        calls = t.nodes("calls", "tree");
    }

    public int multiplications() {
        return multiplications;
    }

    /** How many decimal digits x has. Zero has one. */
    public static int digits(long x) {
        int count = 1;
        while (x >= 10) {
            x /= 10;
            count++;
        }
        return count;
    }

    /** Ten to the power exponent. */
    private static long powerOfTen(int exponent) {
        long power = 1;
        for (int k = 0; k < exponent; k++) {
            power *= 10;
        }
        return power;
    }

    /** x with a bar before its last half digits: 1234 with half 2 is 12|34. */
    private static String splitText(long x, int half) {
        String low = String.valueOf(x % powerOfTen(half));
        return x / powerOfTen(half) + "|" + "0".repeat(half - low.length()) + low;
    }

    /** Return x times y. Neither may be negative, and both must be below 10^8. */
    public long multiply(long x, long y) {
        return multiply(x, y, null, "");
    }

    /** The same, hanging the call's node under parent, as child number part. */
    private long multiply(long x, long y, TracedNode parent, String part) {
        if (x == 0 || y == 0) {
            return 0; // nothing to multiply, so nothing is drawn
        }
        t.enter("multiply", "x", x, "y", y);
        int size = Math.max(digits(x), digits(y));
        if (size == 1) {
            TracedNode leaf = calls.create(1, x + "×" + y);
            if (parent != null) {
                parent.setChild(part, leaf);
            }
            long single = x * y; // the base case: one multiplication of two digits
            multiplications++;
            leaf.note(String.valueOf(single));
            leaf.mark("done");
            t.set("multiplications", multiplications);
            t.exit();
            return single;
        }

        TracedNode node = calls.create(size);
        if (parent != null) {
            parent.setChild(part, node);
        }
        int half = size / 2;
        long scale = powerOfTen(half);
        long a = x / scale, b = x % scale; // x = a·scale + b
        long c = y / scale, d = y % scale; // y = c·scale + d
        node.note(splitText(x, half) + " × " + splitText(y, half));
        node.mark("active");
        long high = multiply(a, c, node, "1");
        long low = multiply(b, d, node, "2");
        // (a - b)(c - d) = ac - ad - bc + bd, so one more product gives the middle: ad + bc = ac + bd - (a - b)(c - d).
        long cross = multiply(Math.abs(a - b), Math.abs(c - d), node, "3");
        if ((a < b) != (c < d)) {
            cross = -cross; // the two differences have opposite signs
        }
        long middle = high + low - cross;
        long product = high * scale * scale + middle * scale + low;
        String sign = cross >= 0 ? "−" : "+";
        t.note(x + " × " + y + " = " + high + " × " + scale * scale + " + (" + high + " + " + low + " " + sign + " "
                + Math.abs(cross) + ") × " + scale + " + " + low);
        node.note(String.valueOf(product));
        node.mark("done");
        t.exit();
        return product;
    }

    public static void run(Json input, Tracer t) {
        long x = input.get("x").asLong();
        long y = input.get("y").asLong();
        t.set("schoolbook multiplications", digits(x) * digits(y));
        long product = new KaratsubaMultiplication(t).multiply(x, y);
        t.set("product", String.valueOf(product));
    }
}

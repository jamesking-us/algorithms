// Fast Fourier transform: multiply two polynomials by turning each into its values at the n-th roots of 1,
// multiplying value by value, and turning the products back into coefficients.
package topics.mathematics;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedGraph;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class FastFourierTransform {
    private FastFourierTransform() {}

    /** Complex numbers, kept as real and imaginary parts and drawn as points of the complex plane. */
    public static final class Values {
        final String name;
        final List<Double> re = new ArrayList<>();
        final List<Double> im = new ArrayList<>();
        final TracedPlane plane;

        Values(String name, int extent, Tracer t) {
            this.name = name;
            plane = t.plane(name, Json.parse("{\"x_min\": " + -extent + ", \"x_max\": " + extent + ", \"y_min\": "
                    + -extent + ", \"y_max\": " + extent + ", \"x_label\": \"real\", \"y_label\": \"imaginary\"}"));
        }

        void add(double x, double y) {
            re.add(x);
            im.add(y);
            plane.add(x, y, name + (re.size() - 1), "dot");
        }

        int size() {
            return re.size();
        }

        void set(int k, double x, double y) {
            re.set(k, x);
            im.set(k, y);
            plane.move(k, x, y);
        }

        void swap(int i, int j) {
            double x = re.get(i);
            double y = im.get(i);
            set(i, re.get(j), im.get(j));
            set(j, x, y);
        }
    }

    /** No value of the polynomial on the unit circle is larger than the sum of its coefficients' sizes. */
    public static int sizeBound(int[] coefficients) {
        int total = 0;
        for (int c : coefficients) total += Math.abs(c);
        return total;
    }

    /** Half the width of a plane that holds values up to the bound, with a margin. */
    public static int extent(int bound) {
        return bound + bound / 4 + 1;
    }

    /** A polynomial's coefficients, lowest power first, padded with zeros to n. */
    public static Values coefficients(String name, int[] given, int n, Tracer t) {
        Values values = new Values(name, extent(sizeBound(given)), t);
        for (int k = 0; k < n; k++) {
            values.add(k < given.length ? given[k] : 0.0, 0.0);
        }
        return values;
    }

    /** Move every element to the index whose binary digits are those of its own index, reversed. */
    public static void reorder(Values values) {
        int n = values.size();
        int j = 0; // i with its bits reversed: counts upwards from the high bit instead of the low one
        for (int i = 1; i < n; i++) {
            int bit = n / 2;
            while (j >= bit) { // this bit of j is 1: clear it and carry into the next lower bit
                j -= bit;
                bit /= 2;
            }
            j += bit;
            if (i < j) values.swap(i, j);
        }
    }

    /** The butterfly network: a column of n nodes before the first stage and after each one, and its wires. */
    public static Json networkDrawing(int n) {
        int stages = 0;
        while ((1 << stages) < n) stages++;
        List<String> nodes = new ArrayList<>();
        for (int stage = 0; stage <= stages; stage++) {
            for (int row = 0; row < n; row++) {
                double x = stages == 0 ? 0.5 : 0.08 + 0.84 * stage / stages;
                double y = n == 1 ? 0.5 : 0.1 + 0.8 * row / (n - 1);
                nodes.add("{\"label\": \"" + row + "\", \"x\": " + x + ", \"y\": " + y + "}");
            }
        }
        List<String> edges = new ArrayList<>();
        int half = 1;
        for (int stage = 0; stage < stages; stage++) {
            for (int row = 0; row < n; row++) {
                int partner = row ^ half; // the other end of its butterfly
                edges.add("[" + (stage * n + row) + ", " + ((stage + 1) * n + row) + "]");
                edges.add("[" + (stage * n + partner) + ", " + ((stage + 1) * n + row) + "]");
            }
            half *= 2;
        }
        return Json.parse("{\"directed\": true, \"nodes\": [" + String.join(", ", nodes)
                + "], \"edges\": [" + String.join(", ", edges) + "]}");
    }

    /**
     * Replace a polynomial's n coefficients by its values at the n-th roots of 1, in place. n must be a power of two.
     *
     * <p>Entry k ends up holding the value at w^k, where w = cos(2π/n) + i·sin(2π/n). With invert, w turns the
     * other way and every butterfly halves its results: that turns values back into coefficients.
     */
    public static void transform(Values values, boolean invert, Tracer t, TracedGraph network) {
        int n = values.size();
        reorder(values);
        int stage = 0;
        for (int size = 2; size <= n; size *= 2) {
            int half = size / 2;
            for (int k = 0; k < half; k++) {
                // The k-th power of the size-th root of 1: k/size of a full turn round the unit circle.
                double angle = 2.0 * Fmath.PI * k / size;
                if (invert) angle = -angle;
                double wr = Fmath.cos(angle);
                double wi = Fmath.sin(angle);
                t.set("w", "e^(" + (invert ? "-" : "") + "2πi·" + k + "/" + size + ")");
                for (int start = 0; start < n; start += size) {
                    int i = start + k;
                    int j = i + half;
                    values.plane.pair(i, j);
                    // i holds the value of the even-indexed half, j that of the odd-indexed half.
                    double ur = values.re.get(i);
                    double ui = values.im.get(i);
                    double vr = values.re.get(j) * wr - values.im.get(j) * wi; // w times the value at j
                    double vi = values.re.get(j) * wi + values.im.get(j) * wr;
                    if (invert) {
                        values.set(i, (ur + vr) * 0.5, (ui + vi) * 0.5);
                        values.set(j, (ur - vr) * 0.5, (ui - vi) * 0.5);
                    } else {
                        values.set(i, ur + vr, ui + vi);
                        values.set(j, ur - vr, ui - vi);
                    }
                    if (network != null) {
                        for (int row : new int[] {i, j}) {
                            network.markEdge(stage * n + i, (stage + 1) * n + row, "tree");
                            network.markEdge(stage * n + j, (stage + 1) * n + row, "tree");
                        }
                    }
                }
            }
            stage++;
        }
        t.set("w", null);
    }

    /** Return the coefficients of the product of two polynomials, each given lowest power first. */
    public static TracedArray multiply(int[] first, int[] second, Tracer t) {
        int length = first.length + second.length - 1;
        int n = 1;
        while (n < length) n *= 2;
        Values a = coefficients("a", first, n, t);
        Values b = coefficients("b", second, n, t);
        t.note("The product has " + length + " coefficients, so both are padded with zeros to " + n + ", a power of two");

        t.note("Transform a: reorder by reversed binary index, then combine pairs, stage by stage");
        transform(a, false, t, null);
        t.note("Transform b in the same way");
        transform(b, false, t, null);

        t.note("Multiply value by value: these are the values of the product at the same points");
        Values c = new Values("c", extent(sizeBound(first) * sizeBound(second)), t); // no value of the product is larger
        for (int k = 0; k < n; k++) {
            c.add(a.re.get(k) * b.re.get(k) - a.im.get(k) * b.im.get(k),
                    a.re.get(k) * b.im.get(k) + a.im.get(k) * b.re.get(k));
        }

        t.note("Transform c back: w turns the other way, and every butterfly halves, which divides by n in the end");
        transform(c, true, t, null);
        t.note("Every value now lies on the real axis, up to rounding error: round each to a whole number");
        TracedArray product = t.array("product", new int[length]);
        for (int k = 0; k < length; k++) {
            product.set(k, (int) Math.floor(c.re.get(k) + 0.5));
        }
        return product;
    }

    /** The decimal digits of x, the units first. */
    public static int[] digits(int x) {
        List<Integer> result = new ArrayList<>();
        result.add(x % 10);
        x /= 10;
        while (x > 0) {
            result.add(x % 10);
            x /= 10;
        }
        return result.stream().mapToInt(Integer::intValue).toArray();
    }

    /** Return x times y, multiplying their digits as the coefficients of two polynomials in 10. */
    public static long multiplyNumbers(int x, int y, Tracer t) {
        int[] units = digits(x);
        int[] first = new int[units.length + 1]; // one more digit, a zero, so that the last carry has a place to go
        System.arraycopy(units, 0, first, 0, units.length);
        TracedArray product = multiply(first, digits(y), t);
        t.note("Each coefficient is a sum of digit products. Carry the tens upwards to get the digits");
        int carry = 0;
        for (int i = 0; i < product.size(); i++) {
            int total = product.get(i) + carry;
            product.set(i, total % 10);
            carry = total / 10;
            t.set("carry", carry);
        }
        long result = 0;
        for (int i = product.size() - 1; i >= 0; i--) {
            result = result * 10 + product.peek(i);
        }
        t.set("product", result);
        return result;
    }

    public static void run(Json input, Tracer t) {
        if (input.has("x")) {
            multiplyNumbers(input.get("x").asInt(), input.get("y").asInt(), t);
        } else if (input.has("values")) {
            int[] given = input.get("values").asIntArray();
            int n = given.length;
            Values values = coefficients("a", given, n, t);
            TracedGraph network = t.graph("network", networkDrawing(n));
            t.note("Each column of the network is the array after one more stage; each pair of crossing wires is a butterfly");
            transform(values, false, t, network);
            t.note("Entry k now holds the value of the polynomial at the k-th of the " + n + " roots of 1");
        } else {
            multiply(input.get("a").asIntArray(), input.get("b").asIntArray(), t);
        }
    }
}

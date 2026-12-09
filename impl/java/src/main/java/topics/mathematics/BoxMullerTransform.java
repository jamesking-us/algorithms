// Box-Muller transform: turn two independent uniform random numbers into two independent normal ones.
//
// Read the uniform pair (u1, u2) as a point in polar form: the angle is 2π·u2, a uniform direction, and
// the radius is sqrt(−2 ln u1). That radius makes the squared distance from the origin exponentially
// distributed, which is exactly how far a pair of independent standard normal numbers lies from (0, 0).
package topics.mathematics;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedArray;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class BoxMullerTransform {
    private BoxMullerTransform() {}

    private static final double LOWEST = -3.0; // the histogram counts samples from -3 to 3 in bins of width 0.5
    private static final double WIDTH = 0.5;

    /** Two independent standard normal numbers from two uniform ones, u1 in (0, 1] and u2 in [0, 1). */
    public static double[] boxMuller(double u1, double u2) {
        double radius = Math.sqrt(-2.0 * Fmath.log(u1));
        double angle = 2.0 * Fmath.PI * u2;
        return new double[] {radius * Fmath.cos(angle), radius * Fmath.sin(angle)};
    }

    /** Add z to its bin. Return false if it lies outside the bins. */
    public static boolean count(TracedArray histogram, double z) {
        int position = (int) Math.floor((z - LOWEST) / WIDTH);
        if (position < 0 || position >= histogram.size()) {
            return false;
        }
        histogram.set(position, histogram.peek(position) + 1);
        return true;
    }

    /** Draw {@code pairs} uniform pairs, transform each and count the results. Return the normal numbers in order. */
    public static List<Double> sample(int pairs, Prng prng, TracedPlane uniform, TracedPlane normal, TracedArray histogram,
            Tracer t) {
        List<Double> values = new ArrayList<>();
        int outside = 0;
        for (int pair = 0; pair < pairs; pair++) {
            double u1 = 1.0 - prng.nextDouble(); // nextDouble is in [0, 1); log needs u1 > 0
            double u2 = prng.nextDouble();
            int quarter = (int) Math.floor(u2 * 4.0); // which quarter turn the angle falls in, shown as a colour on both planes
            int before = uniform.add(u1, u2);
            uniform.group(before, quarter);
            double[] z = boxMuller(u1, u2);
            int after = normal.add(z[0], z[1]);
            normal.group(after, quarter);
            for (double value : z) {
                values.add(value);
                if (!count(histogram, value)) {
                    outside++;
                }
            }
        }
        double total = 0.0;
        for (double z : values) {
            total += z;
        }
        double mean = total / values.size();
        double spread = 0.0;
        for (double z : values) {
            spread += (z - mean) * (z - mean);
        }
        t.set("samples", values.size());
        t.set("mean", mean);
        t.set("variance", spread / values.size());
        t.set("outside the bins", outside);
        return values;
    }

    public static void run(Json input, Tracer t) {
        TracedPlane uniform = t.plane("uniform pairs", Json.parse(
                "{\"x_min\": 0, \"x_max\": 1, \"y_min\": 0, \"y_max\": 1, \"x_label\": \"u1\", \"y_label\": \"u2\"}"));
        TracedPlane normal = t.plane("normal pairs", Json.parse(
                "{\"x_min\": -3.5, \"x_max\": 3.5, \"y_min\": -3.5, \"y_max\": 3.5, \"x_label\": \"z0\", \"y_label\": \"z1\"}"));
        TracedArray histogram = t.array("histogram", new int[12]);
        sample(input.get("pairs").asInt(), new Prng(input.get("seed").asLong()), uniform, normal, histogram, t);
    }
}

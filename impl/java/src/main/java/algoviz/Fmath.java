package algoviz;

/**
 * Elementary functions that give the same bits in every language.
 *
 * <p>The standard exp, log, sin, cos and tanh are allowed to differ in the last digit between
 * languages and platforms, and a single different digit can change which way a randomized
 * algorithm goes. These versions use only +, -, * and /, which IEEE 754 defines exactly, in
 * the same order in all four tracer libraries, so they always agree. They are accurate to
 * about 15 significant digits. Square root, floor, abs, min and max are exact everywhere:
 * use java.lang.Math for those.
 */
public final class Fmath {
    public static final double PI = 3.141592653589793;

    private static final double LN2_HI = 0.6931471803691238;
    private static final double LN2_LO = 1.9082149292705877e-10;
    private static final double INV_LN2 = 1.4426950408889634;
    private static final double PIO2_HI = 1.5707963267341256;
    private static final double PIO2_LO = 6.077100506506192e-11;
    private static final double TWO_OVER_PI = 0.6366197723675814;
    private static final double SQRT2 = 1.4142135623730951;
    private static final double SQRT_HALF = 0.7071067811865476;

    private Fmath() {}

    public static double exp(double x) {
        if (x > 709.0) {
            x = 709.0;
        }
        if (x < -745.0) {
            return 0.0;
        }
        double kf = Math.floor(x * INV_LN2 + 0.5);
        double r = (x - kf * LN2_HI) - kf * LN2_LO;
        double p = 1.0;
        for (int n = 13; n > 0; n--) {
            p = 1.0 + r * p / n;
        }
        int k = (int) kf;
        for (; k > 0; k--) {
            p *= 2.0;
        }
        for (; k < 0; k++) {
            p *= 0.5;
        }
        return p;
    }

    /** Natural logarithm. x must be positive. */
    public static double log(double x) {
        int k = 0;
        while (x >= SQRT2) {
            x *= 0.5;
            k++;
        }
        while (x < SQRT_HALF) {
            x *= 2.0;
            k--;
        }
        double s = (x - 1.0) / (x + 1.0);
        double s2 = s * s;
        double p = 0.0;
        for (int n = 21; n > 1; n -= 2) {
            p = (p + 1.0 / n) * s2;
        }
        return k * LN2_HI + (2.0 * s * (1.0 + p) + k * LN2_LO);
    }

    /** x minus the nearest multiple of pi/2. */
    private static double remainder(double x) {
        double k = Math.floor(x * TWO_OVER_PI + 0.5);
        return (x - k * PIO2_HI) - k * PIO2_LO;
    }

    /** Which multiple of pi/2 is nearest to x, mod 4. */
    private static int quadrant(double x) {
        long quarter = (long) Math.floor(x * TWO_OVER_PI + 0.5);
        return (int) (((quarter % 4) + 4) % 4);
    }

    private static double sinSmall(double r) {
        double r2 = r * r;
        double p = 1.0;
        for (int n = 15; n > 1; n -= 2) {
            p = 1.0 - r2 * p / ((n - 1) * n);
        }
        return r * p;
    }

    private static double cosSmall(double r) {
        double r2 = r * r;
        double p = 1.0;
        for (int n = 16; n > 0; n -= 2) {
            p = 1.0 - r2 * p / ((n - 1) * n);
        }
        return p;
    }

    public static double sin(double x) {
        double r = remainder(x);
        return switch (quadrant(x)) {
            case 0 -> sinSmall(r);
            case 1 -> cosSmall(r);
            case 2 -> -sinSmall(r);
            default -> -cosSmall(r);
        };
    }

    public static double cos(double x) {
        double r = remainder(x);
        return switch (quadrant(x)) {
            case 0 -> cosSmall(r);
            case 1 -> -sinSmall(r);
            case 2 -> -cosSmall(r);
            default -> sinSmall(r);
        };
    }

    public static double tanh(double x) {
        if (x > 20.0) {
            return 1.0;
        }
        if (x < -20.0) {
            return -1.0;
        }
        if (-1.0 < x && x < 1.0) {
            // Near zero, sinh / cosh from their series; the formula below would lose digits.
            double x2 = x * x;
            double s = 1.0;
            double c = 1.0;
            for (int n = 19; n > 1; n -= 2) {
                s = 1.0 + x2 * s / ((n - 1) * n);
                c = 1.0 + x2 * c / ((n - 2) * (n - 1));
            }
            return x * s / c;
        }
        double e = exp(2.0 * x);
        return (e - 1.0) / (e + 1.0);
    }

    /** The logistic function 1 / (1 + e^-x). */
    public static double sigmoid(double x) {
        return 1.0 / (1.0 + exp(-x));
    }
}

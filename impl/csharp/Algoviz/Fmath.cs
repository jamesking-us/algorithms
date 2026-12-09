namespace Algoviz;

/// <summary>
/// Elementary functions that give the same bits in every language.
///
/// The standard Exp, Log, Sin, Cos and Tanh are allowed to differ in the last digit between
/// languages and platforms, and a single different digit can change which way a randomized
/// algorithm goes. These versions use only +, -, * and /, which IEEE 754 defines exactly, in
/// the same order in all four tracer libraries, so they always agree. They are accurate to
/// about 15 significant digits. Square root, floor, abs, min and max are exact everywhere:
/// use System.Math for those.
/// </summary>
public static class Fmath
{
    public const double Pi = 3.141592653589793;

    private const double Ln2Hi = 0.6931471803691238;
    private const double Ln2Lo = 1.9082149292705877e-10;
    private const double InvLn2 = 1.4426950408889634;
    private const double PiO2Hi = 1.5707963267341256;
    private const double PiO2Lo = 6.077100506506192e-11;
    private const double TwoOverPi = 0.6366197723675814;
    private const double Sqrt2 = 1.4142135623730951;
    private const double SqrtHalf = 0.7071067811865476;

    public static double Exp(double x)
    {
        if (x > 709.0) x = 709.0;
        if (x < -745.0) return 0.0;
        double kf = Math.Floor(x * InvLn2 + 0.5);
        double r = (x - kf * Ln2Hi) - kf * Ln2Lo;
        double p = 1.0;
        for (int n = 13; n > 0; n--) p = 1.0 + r * p / n;
        int k = (int)kf;
        for (; k > 0; k--) p *= 2.0;
        for (; k < 0; k++) p *= 0.5;
        return p;
    }

    /// <summary>Natural logarithm. x must be positive.</summary>
    public static double Log(double x)
    {
        int k = 0;
        while (x >= Sqrt2)
        {
            x *= 0.5;
            k++;
        }
        while (x < SqrtHalf)
        {
            x *= 2.0;
            k--;
        }
        double s = (x - 1.0) / (x + 1.0);
        double s2 = s * s;
        double p = 0.0;
        for (int n = 21; n > 1; n -= 2) p = (p + 1.0 / n) * s2;
        return k * Ln2Hi + (2.0 * s * (1.0 + p) + k * Ln2Lo);
    }

    /// <summary>Write x as k * pi/2 + r with r in [-pi/4, pi/4]; return k mod 4 and r.</summary>
    private static (int Quadrant, double R) Reduce(double x)
    {
        double k = Math.Floor(x * TwoOverPi + 0.5);
        double r = (x - k * PiO2Hi) - k * PiO2Lo;
        long quarter = (long)k;
        return ((int)(((quarter % 4) + 4) % 4), r);
    }

    private static double SinSmall(double r)
    {
        double r2 = r * r;
        double p = 1.0;
        for (int n = 15; n > 1; n -= 2) p = 1.0 - r2 * p / ((n - 1) * n);
        return r * p;
    }

    private static double CosSmall(double r)
    {
        double r2 = r * r;
        double p = 1.0;
        for (int n = 16; n > 0; n -= 2) p = 1.0 - r2 * p / ((n - 1) * n);
        return p;
    }

    public static double Sin(double x)
    {
        var (quadrant, r) = Reduce(x);
        return quadrant switch
        {
            0 => SinSmall(r),
            1 => CosSmall(r),
            2 => -SinSmall(r),
            _ => -CosSmall(r),
        };
    }

    public static double Cos(double x)
    {
        var (quadrant, r) = Reduce(x);
        return quadrant switch
        {
            0 => CosSmall(r),
            1 => -SinSmall(r),
            2 => -CosSmall(r),
            _ => SinSmall(r),
        };
    }

    public static double Tanh(double x)
    {
        if (x > 20.0) return 1.0;
        if (x < -20.0) return -1.0;
        if (-1.0 < x && x < 1.0)
        {
            // Near zero, sinh / cosh from their series; the formula below would lose digits.
            double x2 = x * x;
            double s = 1.0;
            double c = 1.0;
            for (int n = 19; n > 1; n -= 2)
            {
                s = 1.0 + x2 * s / ((n - 1) * n);
                c = 1.0 + x2 * c / ((n - 2) * (n - 1));
            }
            return x * s / c;
        }
        double e = Exp(2.0 * x);
        return (e - 1.0) / (e + 1.0);
    }

    /// <summary>The logistic function 1 / (1 + e^-x).</summary>
    public static double Sigmoid(double x) => 1.0 / (1.0 + Exp(-x));
}

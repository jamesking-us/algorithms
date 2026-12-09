// Gaussian elimination: solve a system of linear equations by clearing one column at a time, in whole numbers.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class GaussianElimination
{
    /// <summary>Exchange two equations. The system keeps the same solutions.</summary>
    private static void SwapRows(TracedGrid m, int a, int b)
    {
        for (int j = 0; j < m.Cols; j++)
        {
            int upper = m.Value(a, j);
            int lower = m.Value(b, j);
            m.Set(a, j, lower);
            m.Set(b, j, upper);
        }
    }

    /// <summary>
    /// The fraction in lowest terms, such as -3/2, or as a whole number when the denominator is 1.
    /// </summary>
    public static string FractionText(long numerator, long denominator)
    {
        long a = Math.Abs(numerator), b = Math.Abs(denominator);
        while (b != 0)
        {
            (a, b) = (b, a % b);
        }
        long sign = (numerator < 0) != (denominator < 0) ? -1 : 1;
        long top = sign * (Math.Abs(numerator) / a), bottom = Math.Abs(denominator) / a;
        return bottom == 1 ? $"{top}" : $"{top}/{bottom}";
    }

    /// <summary>
    /// Solve n equations in n unknowns. Row i of m holds the coefficients of equation i, then its right-hand side.
    /// Return the unknowns as fractions in lowest terms, or null if the equations do not have exactly one
    /// solution. Every step stays in whole numbers (Bareiss's form of elimination), so nothing is rounded.
    /// </summary>
    public static string[]? Solve(TracedGrid m, string[] names, Tracer t)
    {
        int n = m.Rows;
        long previous = 1; // the pivot of the step before; every entry a step computes is divisible by it
        for (int k = 0; k < n; k++)
        {
            // Partial pivoting: of the entries in column k on or below the diagonal, take the largest in size.
            int pivotRow = k;
            int largest = Math.Abs(m.Get(k, k));
            for (int i = k + 1; i < n; i++)
            {
                int size = Math.Abs(m.Get(i, k));
                if (size > largest)
                {
                    (pivotRow, largest) = (i, size);
                }
            }
            if (largest == 0)
            {
                for (int i = k; i < n; i++)
                {
                    m.Mark(i, k, "rejected");
                }
                t.Note($"No equation is left to fix {names[k]}: the system does not have exactly one solution");
                return null;
            }
            if (pivotRow != k)
            {
                t.Note($"Swap rows {k + 1} and {pivotRow + 1} to bring {m.Value(pivotRow, k)} onto the diagonal");
                SwapRows(m, k, pivotRow);
            }
            m.Mark(k, k, "pivot");
            long pivot = m.Value(k, k);

            // Clear column k below the pivot: pivot times the row, minus the row's own entry times the pivot row.
            for (int i = k + 1; i < n; i++)
            {
                long factor = m.Get(i, k);
                for (int j = k + 1; j <= n; j++)
                {
                    long above = m.Get(k, j);
                    long here = m.Get(i, j);
                    m.Set(i, j, (int)((pivot * here - factor * above) / previous)); // the division leaves no remainder
                }
                m.Set(i, k, 0);
            }
            previous = pivot;
        }

        // Back-substitution, last equation first. The last pivot is a common denominator for every unknown.
        long common = m.Value(n - 1, n - 1);
        long[] numerators = new long[n]; // unknown i is numerators[i] / common
        string[] solution = new string[n];
        for (int i = n - 1; i >= 0; i--)
        {
            long total = common * m.Get(i, n);
            for (int j = i + 1; j < n; j++)
            {
                total -= m.Get(i, j) * numerators[j]; // move the unknowns already found to the right-hand side
            }
            numerators[i] = total / m.Get(i, i); // again without remainder
            m.Mark(i, i, "done");
            solution[i] = FractionText(numerators[i], common);
            t.Set(names[i], solution[i]);
        }
        return solution;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        JsonElement system = input.GetProperty("system");
        TracedGrid m = t.Grid("matrix", system);
        Solve(m, system.GetProperty("col_labels").EnumerateArray().Select(v => v.GetString()!).ToArray(), t);
    }
}

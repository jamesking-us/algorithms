// LU decomposition: factor a matrix into a lower and an upper triangle once, then solve with it by substitution.
//
// Doolittle's form with partial pivoting: elimination turns A into the upper triangle U, the multiplier
// used to clear each entry is kept in the lower triangle L, and the rows are reordered so that each pivot
// is the largest available. Then PA = LU, and Ax = b is solved as Ly = Pb (forward substitution) followed
// by Ux = y (back substitution). A second right-hand side costs only the two substitutions.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class LuDecomposition
{
    private const double Epsilon = 1e-9; // a pivot smaller than this counts as zero

    /// <summary>Exchange the first <paramref name="columns"/> entries of rows a and b.</summary>
    private static void SwapRows(TracedGrid m, int a, int b, int columns)
    {
        for (int j = 0; j < columns; j++)
        {
            double upper = m.RealValue(a, j);
            double lower = m.RealValue(b, j);
            m.SetReal(a, j, lower);
            m.SetReal(b, j, upper);
        }
    }

    /// <summary>
    /// Factor in place: u holds A on entry and U on return, l receives L, and order[i] is the equation now in row i.
    /// Return false if the matrix is singular (no pivot can be found for some column).
    /// </summary>
    public static bool Decompose(TracedGrid u, TracedGrid l, TracedArray order, Tracer t)
    {
        int n = u.Rows;
        for (int i = 0; i < n; i++)
        {
            l.SetReal(i, i, 1.0); // Doolittle's choice: L has ones on its diagonal
        }
        for (int k = 0; k < n; k++)
        {
            // Partial pivoting: of the entries in column k on or below the diagonal, take the largest in size.
            int pivotRow = k;
            double largest = Math.Abs(u.GetReal(k, k));
            for (int i = k + 1; i < n; i++)
            {
                double size = Math.Abs(u.GetReal(i, k));
                if (size > largest)
                {
                    (pivotRow, largest) = (i, size);
                }
            }
            if (largest < Epsilon)
            {
                for (int i = k; i < n; i++)
                {
                    u.Mark(i, k, "rejected");
                }
                t.Note($"Column {k + 1} has no usable pivot: the matrix is singular and has no LU factors with a nonzero diagonal");
                return false;
            }
            if (pivotRow != k)
            {
                t.Note($"Swap rows {k + 1} and {pivotRow + 1}, in U and in the part of L already filled");
                SwapRows(u, k, pivotRow, n);
                SwapRows(l, k, pivotRow, k);
                order.Swap(k, pivotRow);
            }
            u.Mark(k, k, "pivot");
            double pivot = u.RealValue(k, k);
            // Clear column k below the pivot, and remember each multiplier in L.
            for (int i = k + 1; i < n; i++)
            {
                double factor = u.GetReal(i, k) / pivot;
                l.SetReal(i, k, factor);
                for (int j = k + 1; j < n; j++)
                {
                    double above = u.GetReal(k, j);
                    double here = u.GetReal(i, j);
                    u.SetReal(i, j, here - factor * above);
                }
                u.SetReal(i, k, 0.0);
            }
            u.Mark(k, k, "done");
        }
        return true;
    }

    /// <summary>Solve with the factors. vectors has columns b, Pb, y and x, one row per equation; b is filled in.</summary>
    public static double[] Solve(TracedGrid u, TracedGrid l, TracedArray order, TracedGrid vectors)
    {
        int n = u.Rows;
        for (int i = 0; i < n; i++)
        {
            int source = order.Get(i) - 1;
            double entry = vectors.GetReal(source, 0);
            vectors.SetReal(i, 1, entry); // Pb: b in the pivoted order
        }
        // Forward substitution, Ly = Pb, top row first. L has ones on its diagonal, so nothing is divided.
        for (int i = 0; i < n; i++)
        {
            double total = vectors.GetReal(i, 1);
            for (int j = 0; j < i; j++)
            {
                double entry = l.GetReal(i, j);
                double known = vectors.GetReal(j, 2);
                total -= entry * known;
            }
            vectors.SetReal(i, 2, total);
        }
        // Back substitution, Ux = y, bottom row first.
        var x = new double[n];
        for (int i = n - 1; i >= 0; i--)
        {
            double total = vectors.GetReal(i, 2);
            for (int j = i + 1; j < n; j++)
            {
                double entry = u.GetReal(i, j);
                double known = vectors.GetReal(j, 3);
                total -= entry * known;
            }
            x[i] = total / u.GetReal(i, i);
            vectors.SetReal(i, 3, x[i]);
            vectors.Mark(i, 3, "done");
        }
        return x;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        JsonElement matrix = input.GetProperty("matrix");
        int n = matrix.GetArrayLength();
        string[] labels = Enumerable.Range(1, n).Select(i => $"{i}").ToArray();
        TracedGrid u = t.Grid("U", JsonSerializer.SerializeToElement(new { values = matrix, row_labels = labels, col_labels = labels }));
        TracedGrid l = t.Table("L", labels, labels);
        TracedArray order = t.Array("order", Enumerable.Range(1, n));
        TracedGrid vectors = t.Table("vectors", labels, ["b", "Pb", "y", "x"]);
        JsonElement b = input.GetProperty("b");
        for (int i = 0; i < n; i++)
        {
            vectors.SetReal(i, 0, b[i].GetDouble());
        }
        if (Decompose(u, l, order, t))
        {
            Solve(u, l, order, vectors);
        }
    }
}

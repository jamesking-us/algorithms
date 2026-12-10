// QR decomposition by Gram-Schmidt: factor A into Q, whose columns are orthonormal, times an upper triangle R.
//
// Take the columns of A in order. Scale the first to length 1: that is q1, and its old length is r11.
// Subtract from every later column its component along q1, recording the amounts in the first row of R.
// What is left of the second column is perpendicular to q1; scale it to length 1 for q2, and so on. This
// is the modified form, which removes each q from the remaining columns as soon as it is known, and loses
// less orthogonality to rounding than the classical form, which projects each column onto all earlier q
// at once.
using System.Text.Json;
using Algoviz;

namespace Topics.Mathematics;

public static class QrDecomposition
{
    private const double Epsilon = 1e-9; // a column shorter than this, once the earlier directions are removed, counts as zero

    /// <summary>
    /// The square root by Newton's iteration.
    /// Written out, with a fixed number of steps, so that all four languages of this site compute
    /// exactly the same digits. In your own code, call the library's sqrt.
    /// </summary>
    public static double SquareRoot(double value)
    {
        if (value <= 0.0)
        {
            return 0.0;
        }
        double root = (value + 1.0) / 2.0; // never below the true root
        for (int step = 0; step < 60; step++)
        {
            root = (root + value / root) / 2.0;
        }
        return root;
    }

    /// <summary>Draw column k of q as an arrow from the origin (only when the columns live in the plane).</summary>
    private static void ShowColumn(TracedPlane? plane, TracedGrid q, int k, string state)
    {
        plane?.Path($"column {k + 1}", [(0.0, 0.0), (q.RealValue(0, k), q.RealValue(1, k))], state: state);
    }

    /// <summary>
    /// Factor in place: q holds A on entry and Q on return, and r receives R.
    /// Return false if the columns are linearly dependent, so that some column has nothing left once the
    /// directions before it are removed.
    /// </summary>
    public static bool GramSchmidt(TracedGrid q, TracedGrid r, TracedPlane? plane, Tracer t)
    {
        int m = q.Rows;
        int n = q.Cols;
        for (int k = 0; k < n; k++)
        {
            // The length of what is left of column k.
            double total = 0.0;
            for (int i = 0; i < m; i++)
            {
                double entry = q.GetReal(i, k);
                total += entry * entry;
            }
            double length = SquareRoot(total);
            r.SetReal(k, k, length);
            if (length < Epsilon)
            {
                r.Mark(k, k, "rejected");
                t.Note($"Column {k + 1} is a combination of the columns before it: nothing is left to scale");
                return false;
            }
            for (int i = 0; i < m; i++)
            {
                double entry = q.GetReal(i, k);
                q.SetReal(i, k, entry / length);
            }
            for (int i = 0; i < m; i++)
            {
                q.Mark(i, k, "done");
            }
            ShowColumn(plane, q, k, "done");
            // Remove the direction q_k from every later column, recording how much of it each had.
            for (int j = k + 1; j < n; j++)
            {
                double dot = 0.0;
                for (int i = 0; i < m; i++)
                {
                    double unit = q.RealValue(i, k);
                    double entry = q.GetReal(i, j);
                    dot += unit * entry;
                }
                r.SetReal(k, j, dot);
                for (int i = 0; i < m; i++)
                {
                    double unit = q.RealValue(i, k);
                    double entry = q.RealValue(i, j);
                    q.SetReal(i, j, entry - dot * unit);
                }
                ShowColumn(plane, q, j, "active");
            }
        }
        return true;
    }

    /// <summary>
    /// Fill product with QᵀQ, which is the identity when the columns of Q are orthonormal; return the largest
    /// distance of any entry from the identity's.
    /// </summary>
    public static double CheckOrthonormal(TracedGrid q, TracedGrid product)
    {
        int m = q.Rows;
        int n = q.Cols;
        double worst = 0.0;
        for (int a = 0; a < n; a++)
        {
            for (int b = 0; b < n; b++)
            {
                double dot = 0.0;
                for (int i = 0; i < m; i++)
                {
                    dot += q.RealValue(i, a) * q.RealValue(i, b);
                }
                product.SetReal(a, b, dot);
                double expected = a == b ? 1.0 : 0.0;
                worst = Math.Max(worst, Math.Abs(dot - expected));
            }
        }
        return worst;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Orthonormal");
        JsonElement matrix = input.GetProperty("matrix");
        int m = matrix.GetArrayLength();
        int n = matrix[0].GetArrayLength();
        string[] rowLabels = Enumerable.Range(1, m).Select(i => $"{i}").ToArray();
        string[] columns = Enumerable.Range(1, n).Select(j => $"{j}").ToArray();
        JsonElement spec = JsonSerializer.SerializeToElement(new { values = matrix, row_labels = rowLabels, col_labels = columns });
        t.Grid("A", spec);
        TracedGrid q = t.Grid("Q", spec);
        TracedGrid r = t.Table("R", columns, columns);
        for (int i = 0; i < n; i++)
        {
            for (int j = 0; j < i; j++)
            {
                r.SetReal(i, j, 0.0); // R is upper triangular: nothing below the diagonal
            }
        }
        TracedPlane? plane = null;
        if (m == 2 && input.TryGetProperty("plane", out JsonElement bounds))
        {
            plane = t.Plane("columns", bounds);
            for (int j = 0; j < n; j++)
            {
                plane.Path($"A column {j + 1}", [(0.0, 0.0), (matrix[0][j].GetDouble(), matrix[1][j].GetDouble())]);
                ShowColumn(plane, q, j, "active");
            }
        }
        if (GramSchmidt(q, r, plane, t))
        {
            TracedGrid product = t.Table("QᵀQ", columns, columns);
            double worst = CheckOrthonormal(q, product);
            t.Set("largest error in QᵀQ", worst);
            t.Note("QᵀQ is the identity: the columns of Q are orthonormal, and A = QR");
        }
    }
}

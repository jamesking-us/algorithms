// Simplex method: walk from corner to corner of the feasible region, each step improving the objective, until no neighbour is better.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

/// <summary>
/// The tableau of a problem "maximise c·(x, y) subject to A·(x, y) &lt;= b, x &gt;= 0, y &gt;= 0", with b &gt;= 0.
/// One row per constraint and a last row for the objective, z; one column each for x and y,
/// one slack column per constraint, and the right-hand side. Starting with every slack basic
/// puts the walk at the corner (0, 0).
/// </summary>
public sealed class SimplexMethod
{
    private const double Epsilon = 1e-9; // entries closer to zero than this count as zero
    private static readonly string[] Names = ["x", "y"];

    private readonly TracedGrid _tableau;
    private readonly Tracer _t;
    private readonly int _m;
    private readonly int[] _basis; // which variable each row solves for: slack r to begin with

    /// <summary>The column of the right-hand side.</summary>
    public int Rhs { get; }

    public SimplexMethod(TracedGrid tableau, Tracer t, List<double[]> constraints, double[] objective)
    {
        _tableau = tableau;
        _t = t;
        _m = constraints.Count;
        Rhs = _m + 2;
        _basis = new int[_m];
        for (int r = 0; r < _m; r++)
        {
            _basis[r] = 2 + r;
        }
        for (int r = 0; r < _m; r++)
        {
            for (int c = 0; c <= Rhs; c++)
            {
                double value = 0.0;
                if (c < 2)
                {
                    value = constraints[r][c];
                }
                else if (c == 2 + r)
                {
                    value = 1.0;
                }
                else if (c == Rhs)
                {
                    value = constraints[r][2];
                }
                tableau.SetReal(r, c, value);
            }
        }
        // The objective row holds z - c·(x, y) = 0: a negative entry is a variable worth increasing.
        for (int c = 0; c <= Rhs; c++)
        {
            tableau.SetReal(_m, c, c < 2 ? 0.0 - objective[c] : 0.0);
        }
    }

    public int Basis(int r) => _basis[r];

    public static string Variable(int c) => c < 2 ? Names[c] : "s" + (c - 1);

    public string BasisNames() => string.Join(", ", _basis.Select(Variable));

    /// <summary>Where the walk is: each basic variable equals its row's right-hand side, the others are 0.</summary>
    public (double X, double Y) Corner()
    {
        double[] at = [0.0, 0.0];
        for (int r = 0; r < _m; r++)
        {
            if (_basis[r] < 2)
            {
                at[_basis[r]] = _tableau.RealValue(r, Rhs);
            }
        }
        return (at[0], at[1]);
    }

    /// <summary>The column with the most negative entry in the objective row (Dantzig's rule), or -1 if none is negative.</summary>
    public int Entering()
    {
        int best = -1;
        double lowest = -Epsilon;
        for (int c = 0; c < Rhs; c++)
        {
            double value = _tableau.GetReal(_m, c);
            if (value < lowest)
            {
                best = c;
                lowest = value;
            }
        }
        return best;
    }

    /// <summary>
    /// The ratio test: the row that limits how far the entering variable can grow, or -1 if nothing does.
    /// Only rows with a positive entry in the column limit it; the limit is rhs / entry. Of
    /// equal limits the upper row wins.
    /// </summary>
    public int Leaving(int column)
    {
        int best = -1;
        double smallest = 0.0;
        for (int r = 0; r < _m; r++)
        {
            double entry = _tableau.GetReal(r, column);
            if (entry > Epsilon)
            {
                double ratio = _tableau.GetReal(r, Rhs) / entry;
                _t.Set("ratio", ratio);
                if (best < 0 || ratio < smallest)
                {
                    best = r;
                    smallest = ratio;
                }
            }
        }
        return best;
    }

    /// <summary>Make `column` basic in `row`: scale the row so the pivot is 1, then clear the column from every other row.</summary>
    public void Pivot(int row, int column)
    {
        _tableau.Mark(row, column, "pivot");
        double p = _tableau.RealValue(row, column);
        for (int c = 0; c <= Rhs; c++)
        {
            _tableau.SetReal(row, c, _tableau.RealValue(row, c) / p);
        }
        for (int r = 0; r <= _m; r++)
        {
            double factor = _tableau.RealValue(r, column);
            if (r == row || factor == 0.0)
            {
                continue;
            }
            for (int c = 0; c <= Rhs; c++)
            {
                _tableau.SetReal(r, c, _tableau.RealValue(r, c) - factor * _tableau.RealValue(row, c));
            }
        }
        _tableau.Mark(row, column, "idle");
        _basis[row] = column;
        _t.Set("basis", BasisNames());
    }

    /// <summary>The number to two decimal places without trailing zeros, written the same way in every language.</summary>
    public static string Decimal(double value)
    {
        long hundredths = (long)Math.Floor(Math.Abs(value) * 100.0 + 0.5);
        string text = (hundredths / 100).ToString();
        if (hundredths % 100 != 0)
        {
            text += "." + (hundredths % 100 / 10);
            if (hundredths % 10 != 0)
            {
                text += hundredths % 10;
            }
        }
        return value < 0.0 && hundredths > 0 ? "-" + text : text;
    }

    /// <summary>A constraint as text, such as "x + 2y &lt;= 8".</summary>
    public static string Describe(double a, double b, double rhs)
    {
        string text = "";
        double[] coefficients = [a, b];
        for (int k = 0; k < 2; k++)
        {
            double coefficient = coefficients[k];
            if (coefficient == 0.0)
            {
                continue;
            }
            if (text.Length > 0)
            {
                text += coefficient < 0.0 ? " - " : " + ";
            }
            else if (coefficient < 0.0)
            {
                text += "-";
            }
            if (Math.Abs(coefficient) != 1.0)
            {
                text += Decimal(Math.Abs(coefficient));
            }
            text += Names[k];
        }
        return text + " <= " + Decimal(rhs);
    }

    /// <summary>Two points on the line a·x + b·y = rhs, on opposite edges of the plane.</summary>
    public static List<(double X, double Y)> Line(TracedPlane plane, double a, double b, double rhs)
    {
        if (Math.Abs(b) >= Math.Abs(a))
        {
            return [(plane.XMin, (rhs - a * plane.XMin) / b), (plane.XMax, (rhs - a * plane.XMax) / b)];
        }
        return [((rhs - b * plane.YMin) / a, plane.YMin), ((rhs - b * plane.YMax) / a, plane.YMax)];
    }

    /// <summary>The part of a convex polygon where a·x + b·y &lt;= rhs (one step of Sutherland-Hodgman clipping).</summary>
    public static List<(double X, double Y)> Clip(List<(double X, double Y)> polygon, double a, double b, double rhs)
    {
        var kept = new List<(double X, double Y)>();
        for (int k = 0; k < polygon.Count; k++)
        {
            var (px, py) = polygon[k];
            var (qx, qy) = polygon[(k + 1) % polygon.Count];
            double pOver = a * px + b * py - rhs; // how far each end is past the line; <= 0 is inside
            double qOver = a * qx + b * qy - rhs;
            if (pOver <= 0.0)
            {
                kept.Add((px, py));
            }
            if ((pOver <= 0.0) != (qOver <= 0.0))
            {
                // Where the edge from p to q crosses the line.
                // One end is inside and one is not, so pOver - qOver is never 0.
                double share = pOver / (pOver - qOver);
                kept.Add((px + share * (qx - px), py + share * (qy - py)));
            }
        }
        return kept;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var constraints = input.GetProperty("constraints").EnumerateArray()
            .Select(row => row.EnumerateArray().Select(v => v.GetDouble()).ToArray()).ToList();
        double[] objective = input.GetProperty("objective").EnumerateArray().Select(v => v.GetDouble()).ToArray();
        int m = constraints.Count;
        TracedPlane plane = t.Plane("feasible region", input.GetProperty("plane"));

        // The feasible region: the plane's rectangle cut down by x >= 0, y >= 0 and every constraint.
        List<(double X, double Y)> region =
            [(plane.XMin, plane.YMin), (plane.XMax, plane.YMin), (plane.XMax, plane.YMax), (plane.XMin, plane.YMax)];
        region = Clip(region, -1.0, 0.0, 0.0);
        region = Clip(region, 0.0, -1.0, 0.0);
        foreach (double[] constraint in constraints)
        {
            region = Clip(region, constraint[0], constraint[1], constraint[2]);
            plane.Path(Describe(constraint[0], constraint[1], constraint[2]), Line(plane, constraint[0], constraint[1], constraint[2]));
        }
        plane.Path("feasible region", region, closed: true, state: "done");

        var rows = Enumerable.Range(1, m).Select(r => "row " + r).Append("z").ToList();
        var columns = Names.Concat(Enumerable.Range(1, m).Select(r => "s" + r)).Append("rhs").ToList();
        TracedGrid tableau = t.Table("tableau", rows, columns);
        var simplex = new SimplexMethod(tableau, t, constraints, objective);
        t.Set("basis", simplex.BasisNames());
        int corner = plane.Add(0.0, 0.0, "corner", "diamond");
        plane.Path("route", [(0.0, 0.0)], state: "path");
        // Every point of this line has the same objective value as the corner: the walk pushes it outwards.
        plane.Path("objective", Line(plane, objective[0], objective[1], 0.0), state: "frontier");
        t.Set("z", 0.0);

        int maxPivots = input.GetProperty("max_pivots").GetInt32();
        for (int pivots = 0; pivots <= maxPivots; pivots++)
        {
            int column = simplex.Entering();
            if (column < 0)
            {
                t.Note("No entry of the objective row is negative: no neighbouring corner is better, so this one is optimal");
                plane.Mark(corner, "done");
                return;
            }
            if (pivots == maxPivots)
            {
                t.Note($"Stopped at the limit of {pivots} pivots");
                return;
            }
            t.Set("entering", Variable(column));
            int row = simplex.Leaving(column);
            t.Set("ratio", null);
            if (row < 0)
            {
                // Nothing limits the entering variable: increase it for ever along this edge.
                var (x0, y0) = simplex.Corner();
                double dx = column == 0 ? 1.0 : 0.0;
                double dy = column == 1 ? 1.0 : 0.0;
                for (int r = 0; r < m; r++)
                {
                    if (simplex.Basis(r) < 2)
                    {
                        double change = -tableau.RealValue(r, column);
                        if (simplex.Basis(r) == 0)
                        {
                            dx = change;
                        }
                        else
                        {
                            dy = change;
                        }
                    }
                }
                double reach = (plane.XMax - plane.XMin) + (plane.YMax - plane.YMin);
                plane.Path("unbounded edge", [(x0, y0), (x0 + dx * reach, y0 + dy * reach)], state: "rejected");
                plane.Mark(corner, "rejected");
                t.Note($"No row limits {Variable(column)}: the objective grows without bound along this edge");
                return;
            }
            t.Set("leaving", Variable(simplex.Basis(row)));
            simplex.Pivot(row, column);
            var (x, y) = simplex.Corner();
            plane.Move(corner, x, y);
            plane.Extend("route", x, y);
            double z = tableau.RealValue(m, simplex.Rhs);
            plane.Path("objective", Line(plane, objective[0], objective[1], z), state: "frontier");
            t.Set("z", z);
        }
    }
}

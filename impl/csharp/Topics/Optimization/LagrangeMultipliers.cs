// Lagrange multipliers: minimise f(x, y) on the curve g(x, y) = 0 by Newton's method on the Lagrangian.
//
// At a constrained minimum the contour line of f through the point touches the constraint curve,
// so the two gradients are parallel: ∇f = λ·∇g for some number λ, the multiplier. Together with
// g = 0 that is three equations in x, y and λ. They say the Lagrangian L = f − λ·g is flat in all
// three directions, and Newton's method solves them: a 3-by-3 linear system per step.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class LagrangeMultipliers
{
    private const double Ln10 = 2.302585092994046;
    private const int Ring = 48; // corners of the polygons drawn for circles and ellipses
    private const double Arrow = 0.25; // gradients are drawn this many times their length

    /// <summary>f = (x − a)² + stretch·(y − b)²: elliptical contour lines round (a, b).</summary>
    public readonly record struct Objective(double A, double B, double Stretch);

    /// <summary>g = curve·(x² + y²) + u·x + v·y − w: a circle, or a line if curve is 0.</summary>
    public readonly record struct Constraint(double Curve, double U, double V, double W);

    /// <summary>
    /// The square root by Newton's iteration, written out so that all four languages get the same digits.
    /// Starting above the root, each step at least halves the distance to it, and 60 steps are plenty
    /// for the sizes met here. In your own code, call the library's sqrt.
    /// </summary>
    public static double SquareRoot(double value)
    {
        if (value <= 0.0)
        {
            return 0.0;
        }
        double root = (value + 1.0) / 2.0; // never below the true root
        for (int k = 0; k < 60; k++)
        {
            root = (root + value / root) / 2.0;
        }
        return root;
    }

    public static double FValue(Objective o, double x, double y) =>
        (x - o.A) * (x - o.A) + o.Stretch * (y - o.B) * (y - o.B);

    private static (double X, double Y) FGradient(Objective o, double x, double y) =>
        (2.0 * (x - o.A), 2.0 * o.Stretch * (y - o.B));

    private static double GValue(Constraint c, double x, double y) => c.Curve * (x * x + y * y) + c.U * x + c.V * y - c.W;

    private static (double X, double Y) GGradient(Constraint c, double x, double y) =>
        (2.0 * c.Curve * x + c.U, 2.0 * c.Curve * y + c.V);

    /// <summary>The determinant of a 3-by-3 matrix, expanded along the first row.</summary>
    public static double Det3(double[,] m) =>
        m[0, 0] * (m[1, 1] * m[2, 2] - m[1, 2] * m[2, 1]) - m[0, 1] * (m[1, 0] * m[2, 2] - m[1, 2] * m[2, 0])
        + m[0, 2] * (m[1, 0] * m[2, 1] - m[1, 1] * m[2, 0]);

    /// <summary>Solve m·d = rhs by Cramer's rule; null if m is singular.</summary>
    public static double[]? Solve3(double[,] m, double[] rhs)
    {
        double det = Det3(m);
        if (det == 0.0)
        {
            return null;
        }
        var answer = new double[3];
        for (int col = 0; col < 3; col++)
        {
            var swapped = (double[,])m.Clone();
            for (int r = 0; r < 3; r++)
            {
                swapped[r, col] = rhs[r];
            }
            answer[col] = Det3(swapped) / det;
        }
        return answer;
    }

    /// <summary>Points along g = 0: a circle, or a line long enough to cross the plane.</summary>
    private static List<(double X, double Y)> ConstraintCurve(TracedPlane plane, Constraint con,
        List<(double C, double S)> ring)
    {
        if (con.Curve != 0.0)
        {
            double cx = -con.U / (2.0 * con.Curve);
            double cy = -con.V / (2.0 * con.Curve);
            double r = SquareRoot(con.W / con.Curve + cx * cx + cy * cy);
            return ring.Select(p => (cx + r * p.C, cy + r * p.S)).ToList();
        }
        // u·x + v·y = w: the point nearest the origin, then far along the line both ways.
        double n2 = con.U * con.U + con.V * con.V;
        double px = con.U * con.W / n2, py = con.V * con.W / n2;
        double reach = (plane.XMax - plane.XMin + plane.YMax - plane.YMin) / SquareRoot(n2);
        return [(px - reach * con.V, py + reach * con.U), (px + reach * con.V, py - reach * con.U)];
    }

    /// <summary>The contour line f = level: an ellipse round (a, b).</summary>
    private static List<(double X, double Y)> LevelSet(Objective o, double level, List<(double C, double S)> ring)
    {
        double rx = SquareRoot(level);
        double ry = SquareRoot(level / o.Stretch);
        return ring.Select(p => (o.A + rx * p.C, o.B + ry * p.S)).ToList();
    }

    /// <summary>Newton's method on ∇L = 0, where L = f − λ·g. Returns x, y and λ.</summary>
    public static (double X, double Y, double Lam) NewtonLagrange(TracedPlane plane, TracedGrid table, TracedPlot chart,
        Tracer t, Objective obj, Constraint con, double startX, double startY, double tolerance, int maxSteps,
        List<(double C, double S)> ring)
    {
        double curve = con.Curve;
        double stretch = obj.Stretch;
        double x = startX, y = startY;
        // The first multiplier: the λ that brings λ·∇g closest to ∇f at the start (least squares).
        var (fx, fy) = FGradient(obj, x, y);
        var (gx, gy) = GGradient(con, x, y);
        double gg = gx * gx + gy * gy;
        double lam = gg > 0.0 ? (fx * gx + fy * gy) / gg : 0.0;
        int point = plane.Add(x, y, "x");
        plane.Path("trail", [(x, y)], state: "path");
        for (int step = 0; step <= maxSteps; step++)
        {
            (fx, fy) = FGradient(obj, x, y);
            (gx, gy) = GGradient(con, x, y);
            double g = GValue(con, x, y);
            // ∇L: how far from flat the Lagrangian is. All three parts are zero at a solution.
            double lx = fx - lam * gx;
            double ly = fy - lam * gy;
            table.SetReal(0, 0, x);
            table.SetReal(0, 1, y);
            table.SetReal(0, 2, lam);
            table.SetReal(1, 0, lx);
            table.SetReal(1, 1, ly);
            table.SetReal(1, 2, -g);
            plane.Path("level set of f", LevelSet(obj, FValue(obj, x, y), ring), closed: true, state: "frontier");
            plane.Path("∇f", [(x, y), (x + Arrow * fx, y + Arrow * fy)], state: "active");
            plane.Path("λ·∇g", [(x, y), (x + Arrow * lam * gx, y + Arrow * lam * gy)], state: "pivot");
            t.Set("∇f × ∇g", fx * gy - fy * gx);
            double residual = lx * lx + ly * ly + g * g;
            chart.Add("residual", step, Fmath.Log(Math.Max(residual, 1e-32)) / (2.0 * Ln10));
            if (residual < tolerance * tolerance)
            {
                t.Set("steps", step);
                // Second-order check: is f curving up or down along the constraint? Walk along its tangent.
                double tx = -gy, ty = gx;
                double bend = 2.0 * (1.0 - lam * curve) * tx * tx + 2.0 * (stretch - lam * curve) * ty * ty;
                if (bend > 0)
                {
                    plane.Mark(point, "done");
                    t.Note("∇f = λ·∇g and g = 0, and f curves up along the constraint: a constrained minimum");
                }
                else
                {
                    plane.Mark(point, "rejected");
                    t.Note("∇f = λ·∇g and g = 0, but f curves down along the constraint: this is not a minimum");
                }
                return (x, y, lam);
            }
            if (step == maxSteps)
            {
                break;
            }
            t.Set("step", step + 1);
            // The Jacobian of (Lx, Ly, −g) with respect to (x, y, λ).
            var jacobian = new double[,]
            {
                { 2.0 - lam * 2.0 * curve, 0.0, -gx },
                { 0.0, 2.0 * stretch - lam * 2.0 * curve, -gy },
                { -gx, -gy, 0.0 },
            };
            double[]? d = Solve3(jacobian, [-lx, -ly, g]);
            if (d is null)
            {
                t.Note("The Newton system is singular here: stop");
                return (x, y, lam);
            }
            (x, y, lam) = (x + d[0], y + d[1], lam + d[2]);
            if (!(plane.XMin <= x && x <= plane.XMax && plane.YMin <= y && y <= plane.YMax))
            {
                t.Note("Newton's step has left the map: this start is too far from a solution");
                return (x, y, lam);
            }
            plane.Move(point, x, y);
            plane.Extend("trail", x, y);
        }
        t.Note($"Reached the steps limit, {maxSteps}");
        return (x, y, lam);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        JsonElement o = input.GetProperty("objective");
        JsonElement c = input.GetProperty("constraint");
        var obj = new Objective(o[0].GetDouble(), o[1].GetDouble(), o[2].GetDouble());
        var con = new Constraint(c[0].GetDouble(), c[1].GetDouble(), c[2].GetDouble(), c[3].GetDouble());
        TracedPlane plane = t.Plane("landscape", input.GetProperty("plane"));
        plane.SetField(41, 41, (x, y) => FValue(obj, x, y));
        var ring = new List<(double C, double S)>();
        for (int k = 0; k < Ring; k++)
        {
            ring.Add((Fmath.Cos(2.0 * Fmath.Pi * k / Ring), Fmath.Sin(2.0 * Fmath.Pi * k / Ring)));
        }
        t.Legend("tree", "Constraint g = 0");
        t.Legend("frontier", "Contour line of f");
        t.Legend("active", "∇f");
        t.Legend("pivot", "λ·∇g");
        t.Legend("done", "Constrained minimum");
        t.Legend("rejected", "Not a minimum");
        plane.Path("g = 0", ConstraintCurve(plane, con, ring), closed: con.Curve != 0.0, state: "tree");
        int centre = plane.Add(obj.A, obj.B, "lowest f", "diamond");
        plane.Mark(centre, "target");
        TracedGrid table = t.Table("Newton on the Lagrangian", ["x, y, λ", "∇L"], ["x", "y", "λ"]);
        TracedPlot chart = t.Plot("residual", ["residual"], "step", "log₁₀ of |∇L|");
        JsonElement start = input.GetProperty("start");
        NewtonLagrange(plane, table, chart, t, obj, con, start[0].GetDouble(), start[1].GetDouble(),
            input.GetProperty("tolerance").GetDouble(), input.GetProperty("max_steps").GetInt32(), ring);
    }
}

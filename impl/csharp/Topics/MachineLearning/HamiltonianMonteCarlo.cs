// Hamiltonian Monte Carlo: draw samples from a density by sliding across it like a frictionless puck.
//
// The density p(q) becomes a landscape of height U(q) = -log p(q). Each step gives the puck a random push (a momentum
// drawn from a normal distribution), follows its motion for L leapfrog steps of size eps, and accepts the end point
// with probability exp(H_start - H_end), where H = U(q) + |momentum|^2 / 2 is the total energy. Exact motion keeps H
// fixed, so almost every proposal is accepted however far it travels; the leapfrog's error decides the rest. A
// random-walk Metropolis-Hastings chain runs on the same density for comparison.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class HamiltonianMonteCarlo
{
    /// <summary>-log of an unnormalised density on the plane, and its gradient.</summary>
    public sealed class Target
    {
        private readonly bool _banana;
        private readonly double _rho;
        private readonly double _bend;
        private readonly double _width;

        public Target(JsonElement spec)
        {
            _banana = spec.GetProperty("kind").GetString() == "banana";
            _rho = _banana ? 0.0 : spec.GetProperty("rho").GetDouble();
            _bend = _banana ? spec.GetProperty("bend").GetDouble() : 0.0;
            _width = _banana ? spec.GetProperty("width").GetDouble() : 1.0;
        }

        /// <summary>U(x, y). A correlated normal: (x² - 2ρxy + y²) / (2(1 - ρ²)). A banana: x²/2 + (y - b(x² -
        /// 1))² / (2w²).</summary>
        public double Energy(double x, double y)
        {
            if (_banana)
            {
                double bent = y - _bend * (x * x - 1.0);
                return x * x / 2.0 + bent * bent / (2.0 * _width * _width);
            }
            return (x * x - 2.0 * _rho * x * y + y * y) / (2.0 * (1.0 - _rho * _rho));
        }

        public (double X, double Y) Gradient(double x, double y)
        {
            if (_banana)
            {
                double bent = (y - _bend * (x * x - 1.0)) / (_width * _width);
                return (x - 2.0 * _bend * x * bent, bent);
            }
            double scale = 1.0 - _rho * _rho;
            return ((x - _rho * y) / scale, (y - _rho * x) / scale);
        }

        public double Density(double x, double y) => Fmath.Exp(-Energy(x, y));
    }

    /// <summary>A half step of momentum, then alternating full steps of position and momentum, then a last half
    /// step. Returns the positions visited and the final momentum.</summary>
    public static (List<(double X, double Y)> Path, double Px, double Py) Leapfrog(Target target, double x, double y,
        double px, double py, double eps, int steps)
    {
        var path = new List<(double X, double Y)> { (x, y) };
        (double X, double Y) slope = target.Gradient(x, y);
        px -= eps / 2.0 * slope.X;
        py -= eps / 2.0 * slope.Y;
        for (int step = 0; step < steps; step++)
        {
            x += eps * px;
            y += eps * py;
            path.Add((x, y));
            slope = target.Gradient(x, y);
            if (step < steps - 1)
            {
                px -= eps * slope.X;
                py -= eps * slope.Y;
            }
        }
        px -= eps / 2.0 * slope.X;
        py -= eps / 2.0 * slope.Y;
        return (path, px, py);
    }

    /// <summary>Accept with probability min(1, exp(logRatio)). A uniform number is drawn every time, accepted or
    /// not.</summary>
    public static bool Accepted(Prng prng, double logRatio)
    {
        double u = prng.NextDouble();
        return logRatio >= 0.0 || u < Fmath.Exp(logRatio);
    }

    /// <summary>Newton's method for the square root: the same steps in every language.</summary>
    public static double SquareRoot(double x)
    {
        if (x <= 0.0)
        {
            return 0.0;
        }
        double guess = x > 1.0 ? x : 1.0;
        for (int n = 0; n < 80; n++)
        {
            double better = 0.5 * (guess + x / guess);
            if (better >= guess)
            {
                break;
            }
            guess = better;
        }
        return guess;
    }

    /// <summary>The average distance from one sample to the next; a rejection counts as a jump of zero.</summary>
    public static double MeanJump(List<double> xs, List<double> ys)
    {
        double total = 0.0;
        for (int k = 1; k < xs.Count; k++)
        {
            double dx = xs[k] - xs[k - 1];
            double dy = ys[k] - ys[k - 1];
            total += SquareRoot(dx * dx + dy * dy);
        }
        return total / (xs.Count - 1);
    }

    /// <summary>The correlation between each sample's x and the next one's: near 1 means the chain barely
    /// moves.</summary>
    public static double LagOne(List<double> values)
    {
        double mean = 0.0;
        foreach (double v in values)
        {
            mean += v;
        }
        mean /= values.Count;
        double top = 0.0;
        double bottom = 0.0;
        for (int k = 0; k < values.Count; k++)
        {
            bottom += (values[k] - mean) * (values[k] - mean);
            if (k > 0)
            {
                top += (values[k] - mean) * (values[k - 1] - mean);
            }
        }
        return bottom > 0.0 ? top / bottom : 1.0;
    }

    /// <summary>A non-negative number as text with one decimal, the same in every language.</summary>
    public static string OnePlace(double x)
    {
        int tenths = (int)(x * 10.0 + 0.5);
        return $"{tenths / 10}.{tenths % 10}";
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        var target = new Target(input.GetProperty("target"));
        double eps = input.GetProperty("eps").GetDouble();
        int steps = input.GetProperty("steps").GetInt32();
        double walk = input.GetProperty("walk").GetDouble();
        int samples = input.GetProperty("samples").GetInt32();
        t.Legend("path", "Accepted trajectory");
        t.Legend("rejected", "Rejected trajectory");

        TracedPlane plane = t.Plane("target density", input.GetProperty("plane"));
        plane.SetField(31, 31, target.Density);
        TracedPlot chart = t.Plot("x of each sample", ["HMC", "random walk"], "sample", "x");
        double startX = input.GetProperty("start")[0].GetDouble();
        double startY = input.GetProperty("start")[1].GetDouble();
        List<double> hx = [startX];
        List<double> hy = [startY];
        List<double> wx = [startX];
        List<double> wy = [startY];
        int first = plane.Add(startX, startY);
        plane.Group(first, 0);
        int hmcAccepted = 0;
        int walkAccepted = 0;
        double worst = 0.0;
        t.Set("step size", eps);
        t.Set("leapfrog steps", steps);
        for (int n = 1; n <= samples; n++)
        {
            // HMC: a random push, a simulated slide, then accept or reject the end of the slide.
            double x = hx[^1];
            double y = hy[^1];
            double px = prng.NextGaussian();
            double py = prng.NextGaussian();
            double start = target.Energy(x, y) + (px * px + py * py) / 2.0;
            (List<(double X, double Y)> path, px, py) = Leapfrog(target, x, y, px, py, eps, steps);
            double endX = path[^1].X;
            double endY = path[^1].Y;
            double end = target.Energy(endX, endY) + (px * px + py * py) / 2.0;
            double error = end - start;
            t.Set("energy error", error);
            if ((error >= 0.0 ? error : -error) > (worst >= 0.0 ? worst : -worst))
            {
                worst = error;
            }
            if (Accepted(prng, start - end))
            {
                plane.Path("trajectory", path, false, "path");
                int point = plane.Add(endX, endY);
                plane.Group(point, 0);
                hx.Add(endX);
                hy.Add(endY);
                hmcAccepted++;
            }
            else
            {
                plane.Path("trajectory", path, false, "rejected");
                hx.Add(x);
                hy.Add(y);
            }
            chart.Add("HMC", n, hx[^1]);

            // Random-walk Metropolis-Hastings: a small random step, kept with probability p(new) / p(old).
            x = wx[^1];
            y = wy[^1];
            double dx = prng.NextGaussian();
            double dy = prng.NextGaussian();
            double newX = x + walk * dx;
            double newY = y + walk * dy;
            if (Accepted(prng, target.Energy(x, y) - target.Energy(newX, newY)))
            {
                int point = plane.Add(newX, newY, null, "diamond");
                plane.Group(point, 1);
                wx.Add(newX);
                wy.Add(newY);
                walkAccepted++;
            }
            else
            {
                wx.Add(x);
                wy.Add(y);
            }
            chart.Add("random walk", n, wx[^1]);
        }

        TracedGrid table = t.Table("chains", ["HMC", "random walk"], ["accepted %", "mean jump", "lag-1 correlation of x"]);
        table.Set(0, 0, 100 * hmcAccepted / samples);
        table.Set(1, 0, 100 * walkAccepted / samples);
        double hmcJump = MeanJump(hx, hy);
        double walkJump = MeanJump(wx, wy);
        table.SetReal(0, 1, hmcJump);
        table.SetReal(1, 1, walkJump);
        table.SetReal(0, 2, LagOne(hx));
        table.SetReal(1, 2, LagOne(wx));
        t.Set("largest energy error", worst);
        if (hmcAccepted * 2 < samples)
        {
            t.Note($"Only {hmcAccepted} of {samples} trajectories accepted: with steps this large the leapfrog does not keep the energy, the error grows, and exp(H_start - H_end) is tiny");
        }
        else if (walkJump == 0.0)
        {
            t.Note("Every random-walk proposal was rejected: that chain never left its starting point");
        }
        else if (hmcJump > 2.0 * walkJump)
        {
            t.Note($"Each HMC sample costs {steps} gradient evaluations but moves on average {OnePlace(hmcJump / walkJump)} times as far as a random-walk step");
        }
        else
        {
            t.Note($"With L = {steps} the slide is too short to go anywhere: HMC moves barely further than the random walk, and its samples stay strongly correlated");
        }
    }
}

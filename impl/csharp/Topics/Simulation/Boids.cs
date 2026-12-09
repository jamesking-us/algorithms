// Boids: a flock from three local rules, each boid steering by the neighbours it can see.
//
// Separation: move away from neighbours that are too close. Alignment: match the neighbours'
// average velocity. Cohesion: move towards the neighbours' average position. Every boid works out
// its new velocity from the flock as it was, then all of them move at once. The box wraps around:
// a boid that leaves on one side comes back on the other.
using System.Text.Json;
using Algoviz;

namespace Topics.Simulation;

public static class Boids
{
    private const double Tau = 6.283185307179586;

    /// <summary>The shorter way across a box that wraps around: a difference between -size/2 and size/2.</summary>
    private static double Wrapped(double d, double size)
    {
        if (d > size / 2.0)
        {
            return d - size;
        }
        if (d < -size / 2.0)
        {
            return d + size;
        }
        return d;
    }

    /// <summary>A coordinate that has left the box, brought back in on the other side.</summary>
    private static double Inside(double p, double low, double high)
    {
        if (p >= high)
        {
            return p - (high - low);
        }
        if (p < low)
        {
            return p + (high - low);
        }
        return p;
    }

    public sealed record Weights(double Separation, double Alignment, double Cohesion);

    public sealed class Flock
    {
        public readonly List<double> X = [], Y = [], Vx = [], Vy = [];
        public readonly List<int> Points = [];
        public readonly double Speed, Width, Height;

        /// <summary><paramref name="count"/> boids at random places, flying in random directions.</summary>
        public Flock(TracedPlane plane, int count, double speed, Prng prng)
        {
            Speed = speed;
            Width = plane.XMax - plane.XMin;
            Height = plane.YMax - plane.YMin;
            for (int k = 0; k < count; k++)
            {
                double x = plane.XMin + prng.NextDouble() * Width;
                double y = plane.YMin + prng.NextDouble() * Height;
                double vx = (2.0 * prng.NextDouble() - 1.0) * speed;
                double vy = (2.0 * prng.NextDouble() - 1.0) * speed;
                X.Add(x);
                Y.Add(y);
                Vx.Add(vx);
                Vy.Add(vy);
                Points.Add(plane.Add(x, y));
            }
        }

        public int Count => X.Count;

        /// <summary>The new velocity of boid i, from the boids within <paramref name="sight"/>. Also returns those neighbours.</summary>
        public (double Vx, double Vy, List<int> Neighbours) Steer(int i, double sight, double personal, Weights weights)
        {
            var neighbours = new List<int>();
            double awayX = 0.0, awayY = 0.0; // pushes away from boids closer than `personal`
            double towardX = 0.0, towardY = 0.0; // the sum of the offsets to the neighbours
            double headingX = 0.0, headingY = 0.0; // the sum of the neighbours' velocities
            for (int j = 0; j < Count; j++)
            {
                if (j == i)
                {
                    continue;
                }
                double dx = Wrapped(X[j] - X[i], Width);
                double dy = Wrapped(Y[j] - Y[i], Height);
                double d2 = dx * dx + dy * dy; // squared distances: no square root needed to compare them
                if (d2 < sight * sight)
                {
                    neighbours.Add(j);
                    towardX += dx;
                    towardY += dy;
                    headingX += Vx[j];
                    headingY += Vy[j];
                    if (d2 < personal * personal)
                    {
                        awayX -= dx;
                        awayY -= dy;
                    }
                }
            }
            double vx = Vx[i] + weights.Separation * awayX;
            double vy = Vy[i] + weights.Separation * awayY;
            if (neighbours.Count > 0)
            {
                double count = neighbours.Count;
                vx += weights.Alignment * (headingX / count - Vx[i]) + weights.Cohesion * (towardX / count);
                vy += weights.Alignment * (headingY / count - Vy[i]) + weights.Cohesion * (towardY / count);
            }
            return (vx, vy, neighbours);
        }

        /// <summary>Keep the direction, at cruising speed: boids turn, but neither stop nor race.</summary>
        public (double Vx, double Vy) Cruise(double vx, double vy)
        {
            double speed2 = vx * vx + vy * vy;
            if (speed2 == 0.0)
            {
                return (vx, vy);
            }
            double scale = Speed / Math.Sqrt(speed2);
            return (vx * scale, vy * scale);
        }

        /// <summary>How well the flock is aligned: the length of the summed velocities over the summed speeds, 0 to 1.</summary>
        public double Order()
        {
            double sumX = 0.0, sumY = 0.0, total = 0.0;
            for (int i = 0; i < Count; i++)
            {
                sumX += Vx[i];
                sumY += Vy[i];
                total += Math.Sqrt(Vx[i] * Vx[i] + Vy[i] * Vy[i]);
            }
            return total > 0.0 ? Math.Sqrt(sumX * sumX + sumY * sumY) / total : 0.0;
        }
    }

    /// <summary>A hunter that flies straight across the box. Boids within <c>Fear</c> of it flee.</summary>
    public sealed class Predator(JsonElement spec)
    {
        public double X = spec.GetProperty("at")[0].GetDouble();
        public double Y = spec.GetProperty("at")[1].GetDouble();
        public readonly double Vx = spec.GetProperty("velocity")[0].GetDouble();
        public readonly double Vy = spec.GetProperty("velocity")[1].GetDouble();
        public readonly double Fear = spec.GetProperty("fear").GetDouble();
        public readonly double Flee = spec.GetProperty("flee").GetDouble();
    }

    /// <summary>Sixteen points round a circle, to show how far a boid can see.</summary>
    private static List<(double X, double Y)> SightCircle(double x, double y, double radius) =>
        Enumerable.Range(0, 16).Select(k => (x + radius * Fmath.Cos(Tau * k / 16), y + radius * Fmath.Sin(Tau * k / 16))).ToList();

    /// <summary>Run the flock for <paramref name="frames"/> frames. Boid 0 is highlighted, with the neighbours it can see.</summary>
    public static void Simulate(TracedPlane plane, TracedPlot chart, Tracer t, Flock flock, int frames, double sight,
        double personal, Weights weights, Predator? predator)
    {
        plane.Mark(flock.Points[0], "active");
        var seen = new List<int>();
        int hunter = predator is not null ? plane.Add(predator.X, predator.Y, label: "predator", shape: "diamond") : -1;
        plane.Path("sight", SightCircle(flock.X[0], flock.Y[0], sight), closed: true, state: "active");
        chart.Add("order", 0, flock.Order());
        for (int frame = 1; frame <= frames; frame++)
        {
            t.Set("frame", frame);
            var newVx = new List<double>();
            var newVy = new List<double>();
            for (int i = 0; i < flock.Count; i++)
            {
                var (vx, vy, neighbours) = flock.Steer(i, sight, personal, weights);
                if (predator is not null)
                {
                    double dx = Wrapped(predator.X - flock.X[i], flock.Width);
                    double dy = Wrapped(predator.Y - flock.Y[i], flock.Height);
                    if (dx * dx + dy * dy < predator.Fear * predator.Fear)
                    {
                        vx -= predator.Flee * dx; // flee: steer straight away from the predator
                        vy -= predator.Flee * dy;
                    }
                }
                (vx, vy) = flock.Cruise(vx, vy);
                newVx.Add(vx);
                newVy.Add(vy);
                if (i == 0 && (seen.Count > 0 || neighbours.Count > 0))
                {
                    plane.MarkAll(seen, "idle");
                    seen = neighbours.Select(j => flock.Points[j]).ToList();
                    plane.MarkAll(seen, "frontier");
                }
            }
            // Every boid has decided; now they all move.
            for (int i = 0; i < flock.Count; i++)
            {
                flock.Vx[i] = newVx[i];
                flock.Vy[i] = newVy[i];
                flock.X[i] = Inside(flock.X[i] + flock.Vx[i], plane.XMin, plane.XMax);
                flock.Y[i] = Inside(flock.Y[i] + flock.Vy[i], plane.YMin, plane.YMax);
                plane.Move(flock.Points[i], flock.X[i], flock.Y[i]);
            }
            plane.Path("sight", SightCircle(flock.X[0], flock.Y[0], sight), closed: true, state: "active");
            if (predator is not null)
            {
                predator.X = Inside(predator.X + predator.Vx, plane.XMin, plane.XMax);
                predator.Y = Inside(predator.Y + predator.Vy, plane.YMin, plane.YMax);
                plane.Move(hunter, predator.X, predator.Y);
            }
            chart.Add("order", frame, flock.Order());
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("box", input.GetProperty("plane"));
        TracedPlot chart = t.Plot("alignment", ["order"], "frame", "order, 0 to 1");
        var flock = new Flock(plane, input.GetProperty("boids").GetInt32(), input.GetProperty("speed").GetDouble(),
            new Prng(input.GetProperty("seed").GetUInt64()));
        var weights = new Weights(input.GetProperty("separation").GetDouble(), input.GetProperty("alignment").GetDouble(),
            input.GetProperty("cohesion").GetDouble());
        Predator? predator = input.TryGetProperty("predator", out JsonElement spec) ? new Predator(spec) : null;
        Simulate(plane, chart, t, flock, input.GetProperty("frames").GetInt32(), input.GetProperty("sight").GetDouble(),
            input.GetProperty("personal").GetDouble(), weights, predator);
    }
}

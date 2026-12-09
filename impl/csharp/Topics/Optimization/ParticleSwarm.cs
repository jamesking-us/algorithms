// Particle swarm: particles fly over a landscape, each drawn to its own best find and to the swarm's.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class ParticleSwarm
{
    public readonly record struct Hill(double Cx, double Cy, double Tall, double Wide);

    /// <summary>The landscape: a sum of smooth hills. This is what the swarm tries to raise.</summary>
    public static double Height(IReadOnlyList<Hill> hills, double x, double y)
    {
        double total = 0.0;
        foreach (Hill hill in hills)
        {
            double dx = x - hill.Cx;
            double dy = y - hill.Cy;
            total += hill.Tall * Fmath.Exp(-(dx * dx + dy * dy) / (2.0 * hill.Wide * hill.Wide));
        }
        return total;
    }

    /// <summary>Return the best position any particle visited.</summary>
    public static (double X, double Y) Swarm(TracedPlane plane, TracedPlot chart, Tracer t, IReadOnlyList<Hill> hills,
        int size, int iterations, double inertia, double cognitive, double social, Prng prng)
    {
        var particles = new int[size];
        var vx = new double[size];
        var vy = new double[size];
        // Each particle remembers the best place it has been. The leader is the particle whose
        // memory is the highest of all, so its memory is the swarm's best.
        var bestX = new double[size];
        var bestY = new double[size];
        var bestHeight = new double[size];
        int leader = 0;
        double total = 0.0;
        for (int i = 0; i < size; i++)
        {
            double x = plane.XMin + prng.NextDouble() * (plane.XMax - plane.XMin);
            double y = plane.YMin + prng.NextDouble() * (plane.YMax - plane.YMin);
            particles[i] = plane.Add(x, y);
            plane.Probe(particles[i]);
            bestX[i] = x;
            bestY[i] = y;
            bestHeight[i] = Height(hills, x, y);
            total += bestHeight[i];
            if (bestHeight[i] > bestHeight[leader])
            {
                leader = i;
            }
        }
        plane.Mark(particles[leader], "active");
        int best = plane.Add(bestX[leader], bestY[leader], label: "best", shape: "diamond");
        chart.Add("best", 0, bestHeight[leader]);
        chart.Add("mean", 0, total / size);

        for (int iteration = 1; iteration <= iterations; iteration++)
        {
            t.Set("iteration", iteration);
            total = 0.0;
            for (int i = 0; i < size; i++)
            {
                double x = plane.X(particles[i]);
                double y = plane.Y(particles[i]);
                // New velocity: some of the old one, plus a random pull towards the particle's
                // own best place, plus a random pull towards the swarm's best place.
                double own = prng.NextDouble();
                double swarm = prng.NextDouble();
                vx[i] = inertia * vx[i] + cognitive * own * (bestX[i] - x) + social * swarm * (bestX[leader] - x);
                own = prng.NextDouble();
                swarm = prng.NextDouble();
                vy[i] = inertia * vy[i] + cognitive * own * (bestY[i] - y) + social * swarm * (bestY[leader] - y);
                // Move, staying on the map.
                x = Math.Min(Math.Max(x + vx[i], plane.XMin), plane.XMax);
                y = Math.Min(Math.Max(y + vy[i], plane.YMin), plane.YMax);
                plane.Move(particles[i], x, y);
                plane.Probe(particles[i]);
                double here = Height(hills, x, y);
                total += here;

                if (here > bestHeight[i])
                {
                    bestX[i] = x;
                    bestY[i] = y;
                    bestHeight[i] = here;
                    if (here > bestHeight[leader])
                    {
                        // Another particle has beaten the swarm's best: it becomes the leader.
                        plane.Mark(particles[leader], "idle");
                        leader = i;
                        plane.Mark(particles[leader], "active");
                    }
                    if (i == leader)
                    {
                        plane.Move(best, x, y);
                    }
                }
            }
            chart.Add("best", iteration, bestHeight[leader]);
            chart.Add("mean", iteration, total / size);
        }

        plane.Mark(best, "path");
        return (bestX[leader], bestY[leader]);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        List<Hill> hills = input.GetProperty("hills").EnumerateArray()
            .Select(h => new Hill(h[0].GetDouble(), h[1].GetDouble(), h[2].GetDouble(), h[3].GetDouble()))
            .ToList();
        TracedPlane plane = t.Plane("landscape", input.GetProperty("plane"));
        plane.SetField(33, 33, (x, y) => Height(hills, x, y), relief: true);
        TracedPlot chart = t.Plot("height", ["best", "mean"], "iteration", "height");
        Swarm(plane, chart, t, hills, input.GetProperty("particles").GetInt32(),
            input.GetProperty("iterations").GetInt32(), input.GetProperty("inertia").GetDouble(),
            input.GetProperty("cognitive").GetDouble(), input.GetProperty("social").GetDouble(),
            new Prng(input.GetProperty("seed").GetUInt64()));
    }
}

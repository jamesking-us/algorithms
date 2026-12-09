// Particle filter: locate a robot in a corridor by keeping many guesses, weighting them by what it senses and resampling.
//
// The robot knows the map, where the doors are, but not where it starts. Each particle is a guess at its
// position. Every step repeats three things. Move: each particle moves as the robot says it moved, plus some
// random slip. Weight: the robot measures its distance to the nearest door, and each particle is weighted by
// how likely that reading would be if the robot stood where the particle is. Resample: a new set of particles
// is drawn from the old, each chosen with probability proportional to its weight, so unlikely guesses die out
// and likely ones multiply.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class ParticleFilter
{
    /// <summary>The distance from x to the closest door.</summary>
    public static double NearestDoor(double[] doors, double x)
    {
        double best = -1.0;
        foreach (double door in doors)
        {
            double d = door > x ? door - x : x - door;
            if (best < 0.0 || d < best)
            {
                best = d;
            }
        }
        return best;
    }

    /// <summary>How likely the reading is from position x: a bell curve around the true distance to the nearest door.</summary>
    public static double Likelihood(double[] doors, double x, double reading, double noise)
    {
        double error = reading - NearestDoor(doors, x);
        return Fmath.Exp(-(error * error) / (2.0 * noise * noise));
    }

    /// <summary>Systematic resampling: n evenly spaced pointers, one random offset, walked along the running total of weights.</summary>
    public static int[] Resample(double[] weights, Prng prng)
    {
        int n = weights.Length;
        double total = 0.0;
        foreach (double w in weights)
        {
            total += w;
        }
        double step = total / n;
        double pointer = prng.NextDouble() * step;
        int[] chosen = new int[n];
        double running = weights[0];
        int i = 0;
        for (int k = 0; k < n; k++)
        {
            while (pointer > running && i < n - 1)
            {
                i++;
                running += weights[i];
            }
            chosen[k] = i;
            pointer += step;
        }
        return chosen;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "Robot");
        t.Legend("path", "Door");
        TracedPlane plane = t.Plane("corridor", input.GetProperty("plane"));
        double length = plane.XMax;
        double[] doors = input.GetProperty("doors").EnumerateArray().Select(d => d.GetDouble()).ToArray();
        for (int d = 0; d < doors.Length; d++)
        {
            plane.Path("door " + (d + 1), [(doors[d], 0.0), (doors[d], plane.YMax)], false, "path");
        }
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        int count = input.GetProperty("particles").GetInt32();
        double noise = input.GetProperty("sensor_noise").GetDouble();
        double slip = input.GetProperty("motion_noise").GetDouble();
        bool resampling = input.GetProperty("resample").GetBoolean();

        // With no idea where the robot is, the particles start spread evenly along the corridor, all equally likely.
        // A particle's height on the picture is its weight, as a fraction of the heaviest one's.
        double[] xs = new double[count];
        double[] weights = new double[count];
        int[] particles = new int[count];
        for (int k = 0; k < count; k++)
        {
            double x = (k + 0.5) * length / count;
            xs[k] = x;
            weights[k] = 1.0;
            particles[k] = plane.Add(x, 1.0);
        }
        double robotX = input.GetProperty("start").GetDouble();
        int robot = plane.Add(robotX, 0.0, "robot", "diamond");
        plane.Mark(robot, "target");
        if (!resampling)
        {
            t.Note("Without resampling the particles never move to where the evidence points; only their weights change");
        }

        double[] moves = input.GetProperty("moves").EnumerateArray().Select(m => m.GetDouble()).ToArray();
        for (int step = 1; step <= moves.Length; step++)
        {
            t.Set("step", step);
            // Move: the robot moves, and every particle makes the same move with its own random slip.
            double move = moves[step - 1];
            robotX = robotX + move;
            plane.Move(robot, robotX, 0.0);
            for (int k = 0; k < count; k++)
            {
                double slipK = prng.NextGaussian() * slip;
                double x = Math.Min(Math.Max(xs[k] + move + slipK, 0.0), length);
                xs[k] = x;
                plane.Move(particles[k], x, weights[k]);
            }

            // Weight: the robot reads its distance to the nearest door, with noise, and each weight is
            // multiplied by how well its particle explains the reading.
            double error = prng.NextGaussian() * noise;
            double reading = Math.Max(NearestDoor(doors, robotX) + error, 0.0);
            t.Set("reading", reading);
            double heaviest = 0.0;
            for (int k = 0; k < count; k++)
            {
                weights[k] = weights[k] * Likelihood(doors, xs[k], reading, noise);
                if (weights[k] > heaviest)
                {
                    heaviest = weights[k];
                }
            }
            if (heaviest == 0.0)
            {
                t.Note("No particle explains the reading at all; the weights are reset to equal");
                heaviest = 1.0;
                Array.Fill(weights, 1.0);
            }
            double total = 0.0;
            double squares = 0.0;
            double estimate = 0.0;
            for (int k = 0; k < count; k++)
            {
                weights[k] = weights[k] / heaviest; // only the ratios matter; this keeps them from underflowing
                plane.Move(particles[k], xs[k], weights[k]);
                total += weights[k];
                squares += weights[k] * weights[k];
                estimate += weights[k] * xs[k];
            }
            t.Set("estimate", estimate / total);
            t.Set("effective particles", total * total / squares);

            // Resample: draw a new generation in proportion to the weights; they all weigh the same again.
            if (resampling)
            {
                int[] chosen = Resample(weights, prng);
                xs = chosen.Select(i => xs[i]).ToArray();
                Array.Fill(weights, 1.0);
                for (int k = 0; k < count; k++)
                {
                    plane.Move(particles[k], xs[k], 1.0);
                }
            }
        }
    }
}

// Hill climbing: keep stepping to the highest neighbouring position until no neighbour is higher.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class HillClimbing
{
    public readonly record struct Hill(double Cx, double Cy, double Tall, double Wide);

    /// <summary>Where the neighbours of a position lie, in steps: north, east, south and west, then the four diagonals.</summary>
    private static readonly (int Dx, int Dy)[] Directions =
        [(0, 1), (1, 0), (0, -1), (-1, 0), (1, 1), (1, -1), (-1, -1), (-1, 1)];

    /// <summary>The landscape: a sum of smooth hills. This is what the climber tries to raise.</summary>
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

    /// <summary>Move the climber uphill until it stands on a local maximum. Return the height it reaches.</summary>
    private static double Climb(TracedPlane plane, Tracer t, IReadOnlyList<Hill> hills, int climber, string trail,
        double step, int directions)
    {
        double here = Height(hills, plane.X(climber), plane.Y(climber));
        while (true)
        {
            t.Set("height", here);
            // Look one step away in each direction and remember the highest neighbour that beats this position.
            int best = -1;
            double bestHeight = here;
            var neighbours = new List<int>();
            foreach ((int dx, int dy) in Directions.Take(directions))
            {
                double x = plane.X(climber) + dx * step;
                double y = plane.Y(climber) + dy * step;
                if (x < plane.XMin || x > plane.XMax || y < plane.YMin || y > plane.YMax)
                {
                    continue; // there is no ground beyond the edge
                }
                int neighbour = plane.Add(x, y);
                plane.Probe(neighbour);
                neighbours.Add(neighbour);
                double there = Height(hills, x, y);
                if (there > bestHeight)
                {
                    best = neighbour;
                    bestHeight = there;
                }
            }

            if (best == -1)
            {
                t.Note("No neighbour is higher: this is a local maximum");
                plane.RemoveAll(neighbours);
                return here;
            }
            plane.Mark(best, "active");
            plane.Move(climber, plane.X(best), plane.Y(best));
            plane.Extend(trail, plane.X(best), plane.Y(best));
            plane.RemoveAll(neighbours);
            here = bestHeight;
        }
    }

    /// <summary>Climb from the start, then from <paramref name="restarts"/> random places. Return the highest position reached.</summary>
    public static (double X, double Y) Search(TracedPlane plane, Tracer t, IReadOnlyList<Hill> hills,
        (double X, double Y) start, double step, int directions, int restarts, Prng prng)
    {
        (double x, double y) = start;
        int best = -1;
        double bestHeight = 0.0;
        for (int attempt = 0; attempt <= restarts; attempt++)
        {
            if (attempt > 0)
            {
                // A restart: begin again somewhere chosen at random.
                t.Set("climb", attempt + 1);
                x = plane.XMin + prng.NextDouble() * (plane.XMax - plane.XMin);
                y = plane.YMin + prng.NextDouble() * (plane.YMax - plane.YMin);
            }
            int climber = plane.Add(x, y, label: "climber");
            plane.Probe(climber);
            string trail = attempt == 0 ? "trail" : $"trail {attempt + 1}";
            plane.Path(trail, [(x, y)]);
            double reached = Climb(plane, t, hills, climber, trail, step, directions);

            // Keep whichever climber stands higher: the best so far, or this one.
            if (best == -1 || reached > bestHeight)
            {
                if (best != -1)
                {
                    plane.Remove(best);
                }
                best = climber;
                bestHeight = reached;
                plane.Mark(best, "done");
            }
            else
            {
                plane.Remove(climber);
            }
            t.Set("best height", bestHeight);
        }

        plane.Mark(best, "path");
        return (plane.X(best), plane.Y(best));
    }

    public static void Run(JsonElement input, Tracer t)
    {
        List<Hill> hills = input.GetProperty("hills").EnumerateArray()
            .Select(h => new Hill(h[0].GetDouble(), h[1].GetDouble(), h[2].GetDouble(), h[3].GetDouble()))
            .ToList();
        TracedPlane plane = t.Plane("landscape", input.GetProperty("plane"));
        plane.SetField(33, 33, (x, y) => Height(hills, x, y), relief: true);
        JsonElement start = input.GetProperty("start");
        Search(plane, t, hills, (start[0].GetDouble(), start[1].GetDouble()), input.GetProperty("step").GetDouble(),
            input.GetProperty("directions").GetInt32(), input.GetProperty("restarts").GetInt32(),
            new Prng(input.GetProperty("seed").GetUInt64()));
    }
}

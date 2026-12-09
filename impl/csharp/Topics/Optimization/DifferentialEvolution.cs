// Differential evolution (DE/rand/1/bin): move a population downhill by the differences between members.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class DifferentialEvolution
{
    /// <summary>
    /// A surface. With dx and dy measured from (Cx, Cy),
    /// f = A·dx² + B·dy² + Ripple·(2 − cos(Frequency·dx) − cos(Frequency·dy)).
    /// It is a bowl with its lowest point, 0, at (Cx, Cy); a positive ripple adds a grid of dips to it.
    /// </summary>
    public readonly record struct Surface(double Cx, double Cy, double A, double B, double Ripple, double Frequency);

    /// <summary>The function to minimise. Lower is better.</summary>
    public static double Value(Surface surface, double x, double y)
    {
        double dx = x - surface.Cx;
        double dy = y - surface.Cy;
        double bowl = surface.A * dx * dx + surface.B * dy * dy;
        double dips = 2.0 - Fmath.Cos(surface.Frequency * dx) - Fmath.Cos(surface.Frequency * dy);
        return bowl + surface.Ripple * dips;
    }

    /// <summary>Three different members of the population, none of them the target.</summary>
    public static (int Base, int First, int Second) PickDonors(Prng prng, int size, int target)
    {
        var donors = new List<int>();
        while (donors.Count < 3)
        {
            int candidate = prng.NextInt(size);
            if (candidate != target && !donors.Contains(candidate))
            {
                donors.Add(candidate);
            }
        }
        return (donors[0], donors[1], donors[2]);
    }

    /// <summary>The index of the smallest value; the earliest one if several are equal.</summary>
    public static int Lowest(List<double> values)
    {
        int best = 0;
        for (int i = 1; i < values.Count; i++)
        {
            if (values[i] < values[best])
            {
                best = i;
            }
        }
        return best;
    }

    /// <summary>Add this generation's best and mean value to the chart.</summary>
    private static void Record(TracedPlot chart, Tracer t, int generation, List<double> values)
    {
        double total = 0.0;
        foreach (double v in values)
        {
            total += v;
        }
        double best = values[Lowest(values)];
        chart.Add("best", generation, best);
        chart.Add("mean", generation, total / values.Count);
        t.Set("best value", best);
    }

    /// <summary>
    /// Return the best position found. The population needs at least four members.
    /// A member that is replaced moves at once, so later trials in the same generation already use it.
    /// The first <c>detailed</c> generations are traced step by step; after that only the moves are.
    /// </summary>
    public static (double X, double Y) Evolve(TracedPlane plane, TracedPlot chart, Tracer t, Surface surface,
        int size, int generations, double weight, double crossover, int detailed, Prng prng)
    {
        var members = new List<int>();
        var values = new List<double>();
        for (int k = 0; k < size; k++)
        {
            double x = plane.XMin + prng.NextDouble() * (plane.XMax - plane.XMin);
            double y = plane.YMin + prng.NextDouble() * (plane.YMax - plane.YMin);
            int member = plane.Add(x, y);
            plane.Probe(member);
            members.Add(member);
            values.Add(Value(surface, x, y));
        }
        Record(chart, t, 0, values);

        for (int generation = 1; generation <= generations; generation++)
        {
            t.Set("generation", generation);
            for (int target = 0; target < size; target++)
            {
                if (generation > detailed)
                {
                    t.Pause(); // the steps below still happen, but are no longer recorded
                }
                plane.Mark(members[target], "active");
                (int @base, int first, int second) = PickDonors(prng, size, target);

                // Mutation: start from one donor and add a scaled copy of the step between the other two.
                double baseX = plane.X(members[@base]);
                double baseY = plane.Y(members[@base]);
                double firstX = plane.X(members[first]);
                double firstY = plane.Y(members[first]);
                double secondX = plane.X(members[second]);
                double secondY = plane.Y(members[second]);
                double mutantX = baseX + weight * (firstX - secondX);
                double mutantY = baseY + weight * (firstY - secondY);
                plane.Path("difference", [(secondX, secondY), (firstX, firstY)]);
                plane.Path("mutation", [(baseX, baseY), (mutantX, mutantY)], state: "active");

                // Crossover: the trial takes each coordinate from the mutant with probability
                // `crossover`, and otherwise from the target. One coordinate, chosen at random,
                // always comes from the mutant, so the trial is never a copy of the target.
                int forced = prng.NextInt(2);
                double chanceX = prng.NextDouble();
                double chanceY = prng.NextDouble();
                double trialX = forced == 0 || chanceX < crossover ? mutantX : plane.X(members[target]);
                double trialY = forced == 1 || chanceY < crossover ? mutantY : plane.Y(members[target]);
                // A trial that would leave the map is held at its edge.
                trialX = Math.Min(Math.Max(trialX, plane.XMin), plane.XMax);
                trialY = Math.Min(Math.Max(trialY, plane.YMin), plane.YMax);
                int trial = plane.Add(trialX, trialY, label: "trial");
                plane.Probe(trial);
                double trialValue = Value(surface, trialX, trialY);
                plane.Remove(trial);
                plane.Mark(members[target], "idle");
                t.Resume();

                // Selection: the target moves to the trial's position if that is at least as good.
                if (trialValue <= values[target])
                {
                    plane.Move(members[target], trialX, trialY);
                    values[target] = trialValue;
                }
            }

            if (generation == Math.Min(detailed, generations))
            {
                plane.Path("difference", []);
                plane.Path("mutation", []);
                if (generations > detailed)
                {
                    t.Note("Later generations repeat these steps. From here on only the members that move are shown");
                }
            }
            Record(chart, t, generation, values);
        }

        int best = Lowest(values);
        plane.Mark(members[best], "path");
        return (plane.X(members[best]), plane.Y(members[best]));
    }

    public static void Run(JsonElement input, Tracer t)
    {
        JsonElement shape = input.GetProperty("surface");
        var surface = new Surface(shape[0].GetDouble(), shape[1].GetDouble(), shape[2].GetDouble(),
            shape[3].GetDouble(), shape[4].GetDouble(), shape[5].GetDouble());
        TracedPlane plane = t.Plane("landscape", input.GetProperty("plane"));
        plane.SetField(41, 41, (x, y) => Value(surface, x, y));
        t.Note("Lower is better: the population is looking for the lowest ground");
        TracedPlot chart = t.Plot("value", ["best", "mean"], "generation", "value");
        Evolve(plane, chart, t, surface, input.GetProperty("population").GetInt32(),
            input.GetProperty("generations").GetInt32(), input.GetProperty("weight").GetDouble(),
            input.GetProperty("crossover").GetDouble(), input.GetProperty("detailed_generations").GetInt32(),
            new Prng(input.GetProperty("seed").GetUInt64()));
    }
}

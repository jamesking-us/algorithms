// Retry with exponential backoff and jitter: clients call a service that accepts only `capacity` calls
// per time step and rejects the rest. A rejected client tries again later, and how much later is the whole
// question: at once, after a fixed delay, after a delay that doubles with every rejection, or after a random
// part of that doubling delay (jitter), which is what stops clients that failed together from returning
// together.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class RetryWithBackoff
{
    /// <summary>How many steps a client waits after its <paramref name="rejections"/>-th rejection in a row.</summary>
    public static int WaitSteps(string strategy, int rejections, int @base, int limit, Prng prng)
    {
        if (strategy == "immediate")
        {
            return 1;
        }
        if (strategy == "fixed")
        {
            return @base;
        }
        int window = @base; // base, 2 * base, 4 * base, ... but never more than `limit`
        for (int k = 0; k < rejections - 1; k++)
        {
            if (window >= limit)
            {
                break;
            }
            window *= 2;
        }
        if (window > limit)
        {
            window = limit;
        }
        if (strategy == "exponential")
        {
            return window;
        }
        return 1 + prng.NextInt(window); // full jitter: anywhere in the window, chosen at random
    }

    /// <summary>Run <paramref name="steps"/> time steps. Client c makes its first call at step arrivals[c];
    /// in each step the service serves the first <paramref name="capacity"/> callers, lowest client number
    /// first. Return the step at which each client was served (-1 if it never was) and the number of
    /// rejected calls.</summary>
    public static (int[] ServedAt, int Wasted) Simulate(IReadOnlyList<int> arrivals, int capacity, int steps,
        string strategy, int @base, int limit, Prng prng, TracedGrid timeline, TracedPlot chart, Tracer t)
    {
        int clients = arrivals.Count;
        int[] nextCall = arrivals.ToArray();
        var rejections = new int[clients];
        int[] servedAt = Enumerable.Repeat(-1, clients).ToArray();
        int wasted = 0;
        for (int step = 0; step < steps; step++)
        {
            int calls = 0;
            for (int client = 0; client < clients; client++)
            {
                if (servedAt[client] >= 0 || nextCall[client] != step)
                {
                    continue;
                }
                calls++;
                timeline.Set(client, step, rejections[client] + 1); // which attempt this is
                if (calls <= capacity)
                {
                    servedAt[client] = step;
                    timeline.Mark(client, step, "done");
                }
                else
                {
                    wasted++;
                    rejections[client]++;
                    nextCall[client] = step + WaitSteps(strategy, rejections[client], @base, limit, prng);
                    timeline.Mark(client, step, "rejected");
                }
            }
            chart.Add("calls", step, calls);
            if (calls > capacity)
            {
                t.Set("rejected calls", wasted);
            }
        }
        return (servedAt, wasted);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Served");
        t.Legend("rejected", "Rejected");
        var arrivals = input.GetProperty("arrivals").EnumerateArray().Select(a => a.GetInt32()).ToList();
        int steps = input.GetProperty("steps").GetInt32();
        int capacity = input.GetProperty("capacity").GetInt32();
        TracedGrid timeline = t.Table("calls",
            Enumerable.Range(1, arrivals.Count).Select(c => $"client {c}").ToList(),
            Enumerable.Range(0, steps).Select(s => s.ToString()).ToList());
        TracedPlot chart = t.Plot("load", ["calls", "capacity"], "step", "calls in the step");
        chart.Add("capacity", 0, capacity); // a level line to compare the load against
        chart.Add("capacity", steps - 1, capacity);
        t.Set("rejected calls", 0);
        var (servedAt, wasted) = Simulate(arrivals, capacity, steps, input.GetProperty("strategy").GetString()!,
            input.GetProperty("base").GetInt32(), input.GetProperty("limit").GetInt32(),
            new Prng(input.GetProperty("seed").GetUInt64()), timeline, chart, t);
        int served = 0;
        int last = 0;
        foreach (int step in servedAt)
        {
            if (step >= 0)
            {
                served++;
                if (step > last)
                {
                    last = step;
                }
            }
        }
        if (served == arrivals.Count)
        {
            t.Note($"All {served} clients were served by step {last}, at the price of {wasted} rejected calls");
        }
        else
        {
            t.Note($"After {steps} steps {served} of {arrivals.Count} clients have been served, "
                + $"at the price of {wasted} rejected calls");
        }
    }
}

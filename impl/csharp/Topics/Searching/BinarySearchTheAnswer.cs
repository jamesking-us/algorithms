// Binary search on the answer: the smallest ship capacity that delivers every package in time.
using System.Text.Json;
using Algoviz;

namespace Topics.Searching;

public static class BinarySearchTheAnswer
{
    /// <summary>
    /// Load packages in order, starting a new day whenever the next one would not fit. Return
    /// whether that takes at most days days. Every package must weigh at most capacity.
    /// </summary>
    public static bool ShipsInTime(TracedArray weights, Tracer t, int capacity, int days)
    {
        t.Enter("ships_in_time", [("capacity", capacity)]);
        int day = 1;
        int load = 0;
        int first = 0;
        t.Set("day", day);
        for (int i = 0; i < weights.Length; i++)
        {
            int weight = weights.Get(i);
            if (load + weight > capacity) // does not fit: it goes on the next day
            {
                day++;
                load = 0;
                first = i;
                t.Set("day", day);
                if (day > days)
                {
                    weights.Range("day", 1, 0);
                    t.Exit();
                    return false;
                }
            }
            load += weight;
            weights.Range("day", first, i);
        }
        weights.Range("day", 1, 0);
        t.Exit();
        return true;
    }

    /// <summary>Return the smallest capacity that ships every package, in order, within days days.</summary>
    public static int LeastCapacity(TracedArray weights, Tracer t, int days)
    {
        t.Set("days", days);
        int lo = 0;
        int hi = 0;
        for (int i = 0; i < weights.Length; i++)
        {
            int weight = weights.Peek(i);
            lo = Math.Max(lo, weight); // a ship must carry the heaviest package
            hi += weight; // carrying everything at once always works
        }
        t.Set("lo", lo);
        t.Set("hi", hi);
        while (lo < hi)
        {
            int capacity = lo + (hi - lo) / 2;
            if (ShipsInTime(weights, t, capacity, days))
            {
                hi = capacity; // works: the answer is this or smaller
                t.Set("hi", hi);
            }
            else
            {
                lo = capacity + 1; // too small: so is everything below it
                t.Set("lo", lo);
            }
        }
        t.Set("day", null);
        t.Set("answer", lo);
        return lo;
    }

    public static void Run(JsonElement input, Tracer t) =>
        LeastCapacity(t.Array("weights", input.GetProperty("weights")), t, input.GetProperty("days").GetInt32());
}

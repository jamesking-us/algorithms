// Token bucket rate limiting: a bucket holds up to `capacity` tokens and gains `rate` tokens at
// every tick. A request takes a token and is let through; when the bucket is empty it is dropped.
// Quiet ticks save tokens up to the capacity, so the capacity is the largest burst let through.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class TokenBucket
{
    /// <summary>Serve requests[k] requests at tick k, starting with a full bucket. Return how many
    /// were accepted at each tick.</summary>
    public static List<int> Limit(int capacity, int rate, IReadOnlyList<int> requests, Tracer t)
    {
        TracedArray bucket = t.Array("bucket", Enumerable.Repeat(1, capacity)); // one slot per token the bucket can hold
        TracedGrid ticks = t.Table("ticks", ["requests", "accepted", "dropped", "tokens"],
            Enumerable.Range(0, requests.Count).Select(k => k.ToString()).ToList());
        TracedPlot chart = t.Plot("over time", ["tokens", "requests", "accepted"], "tick", "count");
        int tokens = capacity;
        var acceptedAt = new List<int>();
        bool warned = false; // the first drop gets a note
        for (int now = 0; now < requests.Count; now++)
        {
            // Refill: `rate` tokens a tick, but never more than the bucket holds.
            int added = 0;
            while (added < rate && tokens < capacity)
            {
                bucket.Set(tokens, 1);
                tokens++;
                added++;
            }

            int arriving = requests[now];
            ticks.Set(0, now, arriving);
            int accepted = 0;
            for (int k = 0; k < arriving; k++)
            {
                if (tokens > 0)
                {
                    tokens--; // the request spends a token and goes through
                    bucket.Extent(tokens, capacity);
                    accepted++;
                }
            }
            int dropped = arriving - accepted;
            if (dropped > 0 && !warned)
            {
                t.Note($"The bucket ran dry at tick {now}: {dropped} of {arriving} requests are dropped");
                warned = true;
            }
            ticks.Set(1, now, accepted);
            ticks.Set(2, now, dropped);
            ticks.Set(3, now, tokens);
            if (accepted > 0)
            {
                ticks.Mark(1, now, "target");
            }
            if (dropped > 0)
            {
                ticks.Mark(2, now, "rejected");
            }
            chart.Add("tokens", now, tokens);
            chart.Add("requests", now, arriving);
            chart.Add("accepted", now, accepted);
            acceptedAt.Add(accepted);
        }
        t.Set("accepted", acceptedAt.Sum());
        t.Set("dropped", requests.Sum() - acceptedAt.Sum());
        return acceptedAt;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "Accepted");
        t.Legend("rejected", "Dropped");
        var requests = input.GetProperty("requests").EnumerateArray().Select(r => r.GetInt32()).ToList();
        Limit(input.GetProperty("capacity").GetInt32(), input.GetProperty("rate").GetInt32(), requests, t);
    }
}

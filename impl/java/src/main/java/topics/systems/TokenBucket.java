// Token bucket rate limiting: a bucket holds up to `capacity` tokens and gains `rate` tokens at
// every tick. A request takes a token and is let through; when the bucket is empty it is dropped.
// Quiet ticks save tokens up to the capacity, so the capacity is the largest burst let through.
package topics.systems;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class TokenBucket {
    private TokenBucket() {}

    /**
     * Serve requests[k] requests at tick k, starting with a full bucket. Return how many were
     * accepted at each tick.
     */
    public static List<Integer> limit(int capacity, int rate, int[] requests, Tracer t) {
        int[] slots = new int[capacity];
        Arrays.fill(slots, 1);
        TracedArray bucket = t.array("bucket", slots); // one slot per token the bucket can hold
        List<String> columns = new ArrayList<>();
        for (int k = 0; k < requests.length; k++) {
            columns.add(String.valueOf(k));
        }
        TracedGrid ticks = t.table("ticks", List.of("requests", "accepted", "dropped", "tokens"), columns);
        TracedPlot chart = t.plot("over time", List.of("tokens", "requests", "accepted"), "tick", "count");
        int tokens = capacity;
        List<Integer> acceptedAt = new ArrayList<>();
        boolean warned = false; // the first drop gets a note
        for (int now = 0; now < requests.length; now++) {
            // Refill: `rate` tokens a tick, but never more than the bucket holds.
            int added = 0;
            while (added < rate && tokens < capacity) {
                bucket.set(tokens, 1);
                tokens++;
                added++;
            }

            int arriving = requests[now];
            ticks.set(0, now, arriving);
            int accepted = 0;
            for (int k = 0; k < arriving; k++) {
                if (tokens > 0) {
                    tokens--; // the request spends a token and goes through
                    bucket.extent(tokens, capacity);
                    accepted++;
                }
            }
            int dropped = arriving - accepted;
            if (dropped > 0 && !warned) {
                t.note("The bucket ran dry at tick " + now + ": " + dropped + " of " + arriving + " requests are dropped");
                warned = true;
            }
            ticks.set(1, now, accepted);
            ticks.set(2, now, dropped);
            ticks.set(3, now, tokens);
            if (accepted > 0) {
                ticks.mark(1, now, "target");
            }
            if (dropped > 0) {
                ticks.mark(2, now, "rejected");
            }
            chart.add("tokens", now, tokens);
            chart.add("requests", now, arriving);
            chart.add("accepted", now, accepted);
            acceptedAt.add(accepted);
        }
        int total = 0;
        for (int accepted : acceptedAt) {
            total += accepted;
        }
        t.set("accepted", total);
        t.set("dropped", Arrays.stream(requests).sum() - total);
        return acceptedAt;
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "Accepted");
        t.legend("rejected", "Dropped");
        limit(input.get("capacity").asInt(), input.get("rate").asInt(), input.get("requests").asIntArray(), t);
    }
}

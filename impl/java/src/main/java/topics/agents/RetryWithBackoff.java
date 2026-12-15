// Retry with exponential backoff and jitter: clients call a service that accepts only `capacity` calls
// per time step and rejects the rest. A rejected client tries again later, and how much later is the whole
// question: at once, after a fixed delay, after a delay that doubles with every rejection, or after a random
// part of that doubling delay (jitter), which is what stops clients that failed together from returning
// together.
package topics.agents;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class RetryWithBackoff {
    private RetryWithBackoff() {}

    /** When each client was served (-1 if it never was), and how many calls were rejected. */
    public record Outcome(int[] servedAt, int wasted) {}

    /** How many steps a client waits after its {@code rejections}-th rejection in a row. */
    public static int waitSteps(String strategy, int rejections, int base, int limit, Prng prng) {
        if (strategy.equals("immediate")) {
            return 1;
        }
        if (strategy.equals("fixed")) {
            return base;
        }
        int window = base; // base, 2 * base, 4 * base, ... but never more than `limit`
        for (int k = 0; k < rejections - 1; k++) {
            if (window >= limit) {
                break;
            }
            window *= 2;
        }
        if (window > limit) {
            window = limit;
        }
        if (strategy.equals("exponential")) {
            return window;
        }
        return 1 + prng.nextInt(window); // full jitter: anywhere in the window, chosen at random
    }

    /**
     * Run {@code steps} time steps. Client c makes its first call at step arrivals[c]; in each step the
     * service serves the first {@code capacity} callers, lowest client number first. Return the step at
     * which each client was served and the number of rejected calls.
     */
    public static Outcome simulate(int[] arrivals, int capacity, int steps, String strategy, int base, int limit,
            Prng prng, TracedGrid timeline, TracedPlot chart, Tracer t) {
        int clients = arrivals.length;
        int[] nextCall = arrivals.clone();
        int[] rejections = new int[clients];
        int[] servedAt = new int[clients];
        Arrays.fill(servedAt, -1);
        int wasted = 0;
        for (int step = 0; step < steps; step++) {
            int calls = 0;
            for (int client = 0; client < clients; client++) {
                if (servedAt[client] >= 0 || nextCall[client] != step) {
                    continue;
                }
                calls++;
                timeline.set(client, step, rejections[client] + 1); // which attempt this is
                if (calls <= capacity) {
                    servedAt[client] = step;
                    timeline.mark(client, step, "done");
                } else {
                    wasted++;
                    rejections[client]++;
                    nextCall[client] = step + waitSteps(strategy, rejections[client], base, limit, prng);
                    timeline.mark(client, step, "rejected");
                }
            }
            chart.add("calls", step, calls);
            if (calls > capacity) {
                t.set("rejected calls", wasted);
            }
        }
        return new Outcome(servedAt, wasted);
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Served");
        t.legend("rejected", "Rejected");
        int[] arrivals = input.get("arrivals").asIntArray();
        int steps = input.get("steps").asInt();
        int capacity = input.get("capacity").asInt();
        List<String> rows = new ArrayList<>();
        List<String> columns = new ArrayList<>();
        for (int c = 1; c <= arrivals.length; c++) {
            rows.add("client " + c);
        }
        for (int s = 0; s < steps; s++) {
            columns.add(String.valueOf(s));
        }
        TracedGrid timeline = t.table("calls", rows, columns);
        TracedPlot chart = t.plot("load", List.of("calls", "capacity"), "step", "calls in the step");
        chart.add("capacity", 0, capacity); // a level line to compare the load against
        chart.add("capacity", steps - 1, capacity);
        t.set("rejected calls", 0);
        Outcome outcome = simulate(arrivals, capacity, steps, input.get("strategy").asString(),
                input.get("base").asInt(), input.get("limit").asInt(), new Prng(input.get("seed").asLong()), timeline,
                chart, t);
        int served = 0;
        int last = 0;
        for (int step : outcome.servedAt()) {
            if (step >= 0) {
                served++;
                if (step > last) {
                    last = step;
                }
            }
        }
        if (served == arrivals.length) {
            t.note("All " + served + " clients were served by step " + last + ", at the price of " + outcome.wasted()
                    + " rejected calls");
        } else {
            t.note("After " + steps + " steps " + served + " of " + arrivals.length
                    + " clients have been served, at the price of " + outcome.wasted() + " rejected calls");
        }
    }
}

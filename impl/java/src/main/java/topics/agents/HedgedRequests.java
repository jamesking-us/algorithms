// Hedged requests: a service usually answers quickly and now and then very slowly. Send a request, and
// if no answer has come after a short delay send a second copy and take whichever answers first. The
// slow tail of the latency distribution all but disappears, for a few percent more requests when the
// delay is a high percentile of the usual latency. The service is a stand-in: every latency is drawn from
// the shared Prng, and a slow period makes every copy slow.
package topics.agents;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.Arrays;
import java.util.List;

public final class HedgedRequests {
    private HedgedRequests() {}

    private static final int DETAILED = 10; // requests drawn on the timeline
    // The percentiles on the chart.
    private static final int[] CHARTED = {50, 55, 60, 65, 70, 75, 80, 85, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 100};
    private static final int P50 = 0, P95 = 1, P99 = 2, COPIES = 3; // the columns of the summary table
    public static final int NO_HEDGE = -1;

    /**
     * A stand-in for one call to the service: how long it takes to answer, in milliseconds. Most calls
     * are fast; `slow_percent` of them, and all of them during a slow period, are slow.
     */
    public static int serviceLatency(Json spec, boolean slowPeriod, Prng prng) {
        boolean slow = prng.nextInt(100) < spec.get("slow_percent").asInt();
        if (slow || slowPeriod) {
            int slowFrom = spec.get("slow_from").asInt();
            return slowFrom + prng.nextInt(spec.get("slow_to").asInt() - slowFrom + 1);
        }
        int fastFrom = spec.get("fast_from").asInt();
        return fastFrom + prng.nextInt(spec.get("fast_to").asInt() - fastFrom + 1);
    }

    /**
     * The p-th percentile by nearest rank: the smallest value with at least p percent of the values at
     * or below it.
     */
    public static int percentile(int[] values, int p) {
        int[] ordered = values.clone();
        Arrays.sort(ordered);
        int rank = (p * ordered.length + 99) / 100;
        return ordered[Math.max(rank, 1) - 1];
    }

    /**
     * When the answer arrives if a second copy goes out `delay` after the first, unless the first has
     * answered by then.
     */
    public static int hedged(int first, int second, int delay) {
        if (delay == NO_HEDGE || first <= delay) {
            return first;
        }
        return Math.min(first, delay + second);
    }

    /**
     * Draw up to DETAILED requests from `start` on, one to a row: each copy as a line from when it is
     * sent to when it would answer, and a diamond where the answer that is used arrives.
     */
    private static void drawTimeline(TracedPlane plane, int[] first, int[] second, int delay, int start, Tracer t) {
        double right = plane.xMax();
        int count = Math.min(DETAILED, first.length - start);
        if (delay > 0) {
            plane.path("hedge delay", List.of(new double[] {delay, 0.4}, new double[] {delay, DETAILED + 0.6}), false,
                    "pivot");
        }
        boolean explained = false;
        for (int k = 0; k < count; k++) {
            int i = start + k;
            double y = DETAILED - k;
            plane.path("request " + (i + 1), List.of(new double[] {0.0, y}, new double[] {Math.min(first[i], right), y}),
                    false, "active");
            int answer = hedged(first[i], second[i], delay);
            if (delay != NO_HEDGE && first[i] > delay) {
                plane.path("second copy of request " + (i + 1), List.of(new double[] {delay, y - 0.35},
                        new double[] {Math.min(delay + second[i], right), y - 0.35}), false, "frontier");
            }
            boolean wonBySecond = answer < first[i];
            int point = plane.add(Math.min(answer, right), wonBySecond ? y - 0.35 : y, answer + " ms", "diamond");
            plane.mark(point, "done");
            if (wonBySecond && !explained && delay > 0) {
                explained = true;
                t.note("Request " + (i + 1) + ": no answer after " + delay + " ms, so a second copy goes out. It answers at "
                        + answer + " ms; the first copy would have taken " + first[i] + " ms");
            }
        }
    }

    /** Draw the latency at each charted percentile, without hedging and with it. */
    private static void drawPercentiles(TracedPlot chart, int[] plain, int[] raced, boolean hedging) {
        for (int p : CHARTED) {
            chart.add("without hedging", p, (double) percentile(plain, p));
            if (hedging) {
                chart.add("with hedging", p, (double) percentile(raced, p));
            }
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "First copy");
        t.legend("frontier", "Second copy");
        t.legend("done", "The answer that is used");
        t.legend("pivot", "Hedge delay");
        int n = input.get("requests").asInt();
        int slowFrom = input.get("slow_period_from").asInt();
        int slowTo = input.get("slow_period_to").asInt();
        Json service = input.get("service");
        Prng prng = new Prng(input.get("seed").asLong());
        int[] first = new int[n];
        int[] second = new int[n];
        for (int i = 0; i < n; i++) {
            boolean slowPeriod = slowFrom <= i && i < slowTo;
            first[i] = serviceLatency(service, slowPeriod, prng);
            second[i] = serviceLatency(service, slowPeriod, prng);
        }

        // When to send the second copy: a fixed delay, or a percentile of what one copy takes.
        int delay = input.get("hedge_delay").asInt();
        int hedgePercentile = input.get("hedge_percentile").asInt();
        if (hedgePercentile > 0) {
            delay = percentile(first, hedgePercentile);
            t.set("hedge delay (ms)", delay);
            t.note(hedgePercentile + "% of single requests answer within " + delay
                    + " ms: wait that long before sending a second copy");
        } else if (delay != NO_HEDGE) {
            t.set("hedge delay (ms)", delay);
        }
        int[] raced = new int[n];
        for (int i = 0; i < n; i++) {
            raced[i] = hedged(first[i], second[i], delay);
        }

        TracedPlane plane = t.plane("timeline", input.get("plane"));
        drawTimeline(plane, first, second, delay, input.get("detail_from").asInt(), t);

        t.set("requests", n);
        boolean hedging = delay != NO_HEDGE;
        List<String> rows = hedging ? List.of("without hedging", "with hedging") : List.of("without hedging");
        TracedPlot chart = t.plot("latency by percentile", rows, "percentile", "milliseconds");
        t.note("The chart reads percentiles off all " + n + " requests: the point above 95 is the time within which 95% of "
                + "them were answered. The slow tail is the climb at the right-hand end");
        drawPercentiles(chart, first, raced, hedging);

        TracedGrid summary = t.table("summary", rows, List.of("p50", "p95", "p99", "copies sent"));
        summary.set(0, P50, percentile(first, 50));
        summary.set(0, P95, percentile(first, 95));
        summary.set(0, P99, percentile(first, 99));
        summary.set(0, COPIES, n);
        if (delay == NO_HEDGE) {
            t.note("Half the requests answer within " + percentile(first, 50) + " ms, but one in a hundred takes "
                    + percentile(first, 99) + " ms or more: the tail, not the median, is what a user of many calls feels");
            return;
        }
        int extra = 0;
        int wasted = 0; // second copies sent during the slow period
        for (int i = 0; i < n; i++) {
            if (first[i] > delay) {
                extra++;
                if (slowFrom <= i && i < slowTo) {
                    wasted++;
                }
            }
        }
        summary.set(1, P50, percentile(raced, 50));
        summary.set(1, P95, percentile(raced, 95));
        summary.set(1, P99, percentile(raced, 99));
        summary.set(1, COPIES, n + extra);
        t.set("extra load", (200 * extra + n) / (2 * n) + "%");
        int before = percentile(first, 50);
        int after = percentile(raced, 50);
        String median = after == before ? "stays at " + after + " ms" : "goes from " + before + " ms to " + after + " ms";
        t.note(extra + " second copies for " + n + " requests. The 99th percentile goes from " + percentile(first, 99)
                + " ms to " + percentile(raced, 99) + " ms and the median " + median);
        if (wasted > 0) {
            t.note(wasted + " of the second copies went out during the slow period, when a second copy is as slow as "
                    + "the first: they bought almost nothing and added load to a service already in trouble");
        }
    }
}

// Continuous batching: an inference server runs a fixed number of requests side by side, one token
// for each of them per step. Static batching fills the slots once and admits nobody until the whole
// batch has finished, so a slot whose request ended early sits idle. Continuous batching gives a slot
// to the next waiting request in the step it becomes free.
//
// Nothing is generated here: a request is an arrival time and a number of output tokens, both made up.
package topics.languagemodels;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

public final class ContinuousBatching {
    private static final int ARRIVES = 0, TOKENS = 1, STATIC = 2, CONTINUOUS = 3; // the rows of the requests table
    private static final List<String> ROWS = List.of("arrives", "tokens", "static latency", "continuous latency");
    private static final int FREE = -1;

    private ContinuousBatching() {}

    /** total / count to one decimal place, written the same way in every language. */
    public static String tenths(int total, int count) {
        int scaled = (total * 10 + count / 2) / count;
        return scaled / 10 + "." + scaled % 10;
    }

    /** Run every request to its end. requests[i] is {arrival step, output tokens}. Returns each one's finishing step. */
    public static int[] serve(int[][] requests, int slots, boolean continuous,
            TracedGrid timeline, TracedQueue waiting, TracedGrid summary, Tracer t) {
        int n = requests.length;
        int[] running = new int[slots]; // the request in each slot
        Arrays.fill(running, FREE);
        int[] left = new int[n]; // tokens each request still has to write
        for (int i = 0; i < n; i++) {
            left[i] = requests[i][1];
        }
        int[] finished = new int[n];
        int arrived = 0;
        int done = 0;
        int step = 0;
        while (done < n) {
            t.set("step", step);
            while (arrived < n && requests[arrived][0] <= step) {
                waiting.push(arrived + 1);
                arrived++;
            }

            // Admission. Static batching waits until every slot is free; continuous batching fills any free slot.
            boolean batchOver = true;
            for (int request : running) {
                batchOver = batchOver && request == FREE;
            }
            for (int s = 0; s < slots; s++) {
                if (running[s] == FREE && (continuous || batchOver) && !waiting.isEmpty()) {
                    running[s] = waiting.pop() - 1;
                }
            }

            // One step of the model: every running request writes one token.
            for (int s = 0; s < slots; s++) {
                int request = running[s];
                if (request != FREE) {
                    timeline.set(s, step, request + 1);
                    left[request]--;
                    if (left[request] == 0) {
                        timeline.mark(s, step, "done");
                        finished[request] = step + 1;
                        done++;
                        summary.set(continuous ? CONTINUOUS : STATIC, request, finished[request] - requests[request][0]);
                    }
                } else if (!waiting.isEmpty()) {
                    timeline.mark(s, step, "rejected"); // a free slot while somebody waits
                }
            }
            for (int s = 0; s < slots; s++) {
                if (running[s] != FREE && left[running[s]] == 0) {
                    running[s] = FREE;
                }
            }
            step++;
        }
        return finished;
    }

    private static int totalLatency(int[][] requests, int[] finished) {
        int total = 0;
        for (int i = 0; i < requests.length; i++) {
            total += finished[i] - requests[i][0];
        }
        return total;
    }

    private static int latest(int[] finished) {
        int latest = 0;
        for (int step : finished) {
            latest = Math.max(latest, step);
        }
        return latest;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Last token of a request");
        t.legend("rejected", "Idle slot while a request waits");
        List<Json> items = input.get("requests").asList();
        int n = items.size();
        int[][] requests = new int[n][];
        int allTokens = 0;
        for (int i = 0; i < n; i++) {
            requests[i] = new int[] {items.get(i).get(0).asInt(), items.get(i).get(1).asInt()};
            allTokens += requests[i][1];
        }
        int slots = input.get("slots").asInt();
        List<String> numbers = new ArrayList<>();
        for (int i = 1; i <= n; i++) {
            numbers.add(Integer.toString(i));
        }
        TracedGrid summary = t.table("requests", ROWS, numbers);
        for (int i = 0; i < n; i++) {
            summary.set(ARRIVES, i, requests[i][0]);
            summary.set(TOKENS, i, requests[i][1]);
        }

        // A first run of each policy without drawing tells how many steps the timelines need.
        Tracer quiet = Tracer.none();
        List<String> slotNames = new ArrayList<>();
        for (int s = 1; s <= slots; s++) {
            slotNames.add("slot " + s);
        }
        List<String> longest = Collections.nCopies(requests[n - 1][0] + allTokens, "");
        int horizon = 0;
        for (boolean continuous : new boolean[] {false, true}) {
            int[] finished = serve(requests, slots, continuous, quiet.table("timeline", slotNames, longest),
                    quiet.queue("waiting"), quiet.table("requests", ROWS, numbers), quiet);
            horizon = Math.max(horizon, latest(finished));
        }
        List<String> steps = new ArrayList<>();
        for (int c = 0; c < horizon; c++) {
            steps.add(Integer.toString(c));
        }
        TracedQueue waiting = t.queue("waiting");

        t.note("Static batching: nobody is admitted until every request of the batch has finished");
        TracedGrid staticTimeline = t.table("static", slotNames, steps);
        int[] fixedBatches = serve(requests, slots, false, staticTimeline, waiting, summary, t);
        t.set("static: all finished at", latest(fixedBatches));
        t.set("static: mean latency", tenths(totalLatency(requests, fixedBatches), n));

        t.note("Continuous batching: a free slot is filled in the same step");
        TracedGrid continuousTimeline = t.table("continuous", slotNames, steps);
        int[] rolling = serve(requests, slots, true, continuousTimeline, waiting, summary, t);
        t.set("continuous: all finished at", latest(rolling));
        t.set("continuous: mean latency", tenths(totalLatency(requests, rolling), n));
    }
}

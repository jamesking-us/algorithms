// Weighted interval scheduling: the most valuable set of jobs of which no two overlap.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.Comparator;
import java.util.List;

public final class WeightedIntervalScheduling {
    private WeightedIntervalScheduling() {}

    private static final int FROM = 0, TO = 1, VALUE = 2, BEFORE = 3, BEST = 4; // the columns of the table

    /** Jobs are named A, B, C, ... in input order. */
    public static String name(int k) {
        return String.valueOf((char) ('A' + k));
    }

    /** Draw the job in table row {@code row} as a bar from its start to its finish, row 1 at the top. */
    private static void draw(TracedPlane timeline, List<Integer> order, int row, int n, int start, int finish, String state) {
        double y = n + 1 - row;
        timeline.path(name(order.get(row - 1)), List.of(new double[] {start, y}, new double[] {finish, y}), false, state);
    }

    /**
     * Return the indices of a set of jobs of greatest total value of which no two overlap.
     * There is at least one job, and every job finishes after it starts. One may start at the
     * moment another finishes.
     */
    public static List<Integer> schedule(int[] starts, int[] finishes, int[] values, Tracer t) {
        int n = starts.length;
        List<Integer> order = new ArrayList<>();
        for (int k = 0; k < n; k++) {
            order.add(k);
        }
        // Earliest finish first; ties stay in input order, because List.sort is a stable sort.
        order.sort(Comparator.comparingInt(k -> finishes[k]));
        List<String> names = new ArrayList<>();
        names.add("none");
        for (int k : order) {
            names.add(name(k));
        }
        TracedGrid jobs = t.table("jobs", names, List.of("from", "to", "value", "p", "best"));
        int last = 0;
        for (int finish : finishes) {
            last = Math.max(last, finish);
        }
        TracedPlane timeline = t.plane("timeline", Json.parse("{\"x_min\": 0, \"x_max\": " + last
                + ", \"y_min\": 0, \"y_max\": " + (n + 1) + ", \"x_label\": \"time\"}"));
        for (int row = 1; row <= n; row++) {
            int k = order.get(row - 1);
            jobs.set(row, FROM, starts[k]);
            jobs.set(row, TO, finishes[k]);
            jobs.set(row, VALUE, values[k]);
            timeline.add(starts[k], n + 1 - row, name(k), "dot");
            draw(timeline, order, row, n, starts[k], finishes[k], null);
        }
        jobs.set(0, BEST, 0); // no jobs at all are worth nothing

        for (int j = 1; j <= n; j++) {
            int start = jobs.get(j, FROM);
            draw(timeline, order, j, n, start, jobs.value(j, TO), "active");
            timeline.path("start", List.of(new double[] {start, 0.0}, new double[] {start, n + 1}), false, "pivot");
            // p(j): the last row whose job is over by the time job j starts. The "to" column is sorted.
            int p = 0;
            int lo = 1, hi = j - 1;
            while (lo <= hi) {
                int mid = (lo + hi) / 2;
                if (jobs.get(mid, TO) <= start) {
                    p = mid;
                    lo = mid + 1;
                } else {
                    hi = mid - 1;
                }
            }
            jobs.set(j, BEFORE, p);
            int value = jobs.get(j, VALUE);
            int withJ = jobs.get(p, BEST); // job j, then the best of rows 1..p
            int withoutJ = jobs.get(j - 1, BEST); // the best of rows 1..j-1
            jobs.set(j, BEST, Math.max(value + withJ, withoutJ));
            draw(timeline, order, j, n, start, jobs.value(j, TO), null);
        }
        timeline.path("start", List.of(), false, null);
        t.set("best", jobs.value(n, BEST));

        // Walk back from the last row. Take job j if it is worth taking, then jump to p(j).
        List<Integer> chosen = new ArrayList<>();
        int j = n;
        while (j > 0) {
            int p = jobs.value(j, BEFORE);
            if (jobs.value(j, VALUE) + jobs.value(p, BEST) >= jobs.value(j - 1, BEST)) {
                chosen.add(order.get(j - 1));
                jobs.mark(j, BEST, "path");
                draw(timeline, order, j, n, jobs.value(j, FROM), jobs.value(j, TO), "path");
                for (int k = j - 1; k > p; k--) { // rows p+1..j-1 all overlap job j
                    jobs.mark(k, BEST, "rejected");
                    draw(timeline, order, k, n, jobs.value(k, FROM), jobs.value(k, TO), "rejected");
                }
                j = p;
            } else {
                jobs.mark(j, BEST, "rejected");
                draw(timeline, order, j, n, jobs.value(j, FROM), jobs.value(j, TO), "rejected");
                j--;
            }
        }
        Collections.reverse(chosen);
        return chosen;
    }

    public static void run(Json input, Tracer t) {
        schedule(input.get("starts").asIntArray(), input.get("finishes").asIntArray(), input.get("values").asIntArray(), t);
    }
}

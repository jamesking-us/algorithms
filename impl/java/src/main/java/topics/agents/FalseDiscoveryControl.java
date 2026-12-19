// False discovery control: a new version is compared with the old one on many metrics at once, and each
// comparison gives a p-value. Testing every one at 0.05 finds differences that are not there; Bonferroni
// divides the threshold by the number of tests and misses real ones; Benjamini-Hochberg sorts the
// p-values and compares the k-th smallest with k times the Bonferroni threshold, which bounds the share
// of false discoveries among what it declares. The pass and fail results are illustrative, made by a
// stated rule from the shared Prng, and which metrics really changed is known only because of that.
package topics.agents;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class FalseDiscoveryControl {
    private FalseDiscoveryControl() {}

    private static final String NAMES = "ABCDEFGHIJKLMNOPQRST";

    // The rows of the table.
    private static final int REAL = 0, OLD_ONLY = 1, NEW_ONLY = 2, P_VALUE = 3, RANK = 4, PLAIN = 5, BONFERRONI = 6,
            HOCHBERG = 7;

    /** How many tasks only the old version passed and how many only the new one. */
    public record Disagreements(int oldOnly, int newOnly) {}

    /**
     * How many metrics a method declared, how many of those did not really change, and how many real
     * changes it missed.
     */
    public record Verdicts(int found, int wrong, int missed) {}

    /**
     * Illustrative data, not measurements: run both versions on `tasks` tasks for one metric. A task
     * has a difficulty from 0 to 99, and a version passes when its skill, moved up or down by as much
     * as `luck`, is above it; the new version's skill is higher by `lift`.
     */
    public static Disagreements disagreements(int tasks, int skill, int lift, int luck, Prng prng) {
        int oldOnly = 0;
        int newOnly = 0;
        for (int task = 0; task < tasks; task++) {
            int difficulty = prng.nextInt(100);
            int luckOld = prng.nextInt(2 * luck + 1) - luck;
            int luckNew = prng.nextInt(2 * luck + 1) - luck;
            boolean oldPasses = skill + luckOld > difficulty;
            boolean newPasses = skill + lift + luckNew > difficulty;
            if (oldPasses && !newPasses) {
                oldOnly++;
            } else if (newPasses && !oldPasses) {
                newOnly++;
            }
        }
        return new Disagreements(oldOnly, newOnly);
    }

    /**
     * The exact two-sided sign test on the tasks where the versions disagree: if neither were better,
     * each disagreement would go either way like a fair coin. The p-value is the chance that a fair
     * coin splits them at least this unevenly.
     */
    public static double signTest(int oldOnly, int newOnly) {
        int n = oldOnly + newOnly;
        int larger = Math.max(oldOnly, newOnly);
        double term = 1.0;
        for (int i = 0; i < n; i++) {
            term *= 0.5; // the chance of all n going one way
        }
        double tail = 0.0;
        for (int j = n; j >= larger; j--) {
            tail += term;
            term = term * j / (n - j + 1); // from "j go one way" to "j - 1 go one way"
        }
        return Math.min(2.0 * tail, 1.0);
    }

    /** The metrics in order of p-value, smallest first; of two equal ones the earlier metric first. */
    public static List<Integer> byPValue(double[] p) {
        List<Integer> order = new ArrayList<>();
        for (int i = 0; i < p.length; i++) {
            int place = order.size();
            while (place > 0 && p[order.get(place - 1)] > p[i]) {
                place--;
            }
            order.add(place, i);
        }
        return order;
    }

    /** Is p at most k times the Bonferroni threshold alpha / m? Written without the division. */
    public static boolean within(double p, int k, int m, double alpha) {
        return p * m <= k * alpha;
    }

    /**
     * The Benjamini-Hochberg step-up: the largest rank k whose p-value is within k times the Bonferroni
     * threshold. Every metric up to that rank is declared, including any that are above their own line.
     * Returns 0 when no rank qualifies.
     */
    public static int hochbergCutoff(double[] p, List<Integer> order, double alpha, TracedPlane plane, int[] points) {
        int m = p.length;
        for (int k = m; k > 0; k--) {
            int i = order.get(k - 1);
            plane.probe(points[i]);
            if (within(p[i], k, m, alpha)) {
                return k;
            }
        }
        return 0;
    }

    /** Show one method's verdicts. */
    private static Verdicts declare(TracedGrid table, int row, boolean[] declared, int[] real) {
        int found = 0;
        int wrong = 0;
        int missed = 0;
        for (int i = 0; i < declared.length; i++) {
            if (declared[i]) {
                found++;
                table.setText(row, i, "yes");
                if (real[i] == 1) {
                    table.mark(row, i, "done");
                } else {
                    wrong++;
                    table.mark(row, i, "target");
                }
            } else if (real[i] == 1) {
                missed++;
                table.setText(row, i, "miss");
                table.mark(row, i, "frontier");
            }
        }
        return new Verdicts(found, wrong, missed);
    }

    private static String summary(Verdicts v) {
        return v.found() + " declared, " + v.wrong() + " false, " + v.missed() + " missed";
    }

    public static void run(Json input, Tracer t) {
        t.legend("path", "Really changed");
        t.legend("done", "Declared, and real");
        t.legend("target", "Declared, but nothing changed: a false discovery");
        t.legend("frontier", "A real change that was missed");
        t.legend("visited", "Uncorrected line");
        t.legend("tree", "Bonferroni line");
        t.legend("pivot", "Benjamini-Hochberg line");
        int[] real = input.get("real").asIntArray();
        int[] given = input.get("given").asIntArray();
        int m = real.length;
        double alpha = input.get("alpha").asInt() / 100.0;
        List<String> names = new ArrayList<>();
        for (int i = 0; i < m; i++) {
            names.add(String.valueOf(NAMES.charAt(i)));
        }
        TracedGrid table = t.table("metrics", List.of("really changed", "only old passes", "only new passes",
                "p-value (%)", "rank", "uncorrected", "Bonferroni", "Benjamini-Hochberg"), names);
        TracedPlane plane = t.plane("sorted p-values", input.get("plane"));
        double top = plane.yMax();

        // One p-value per metric.
        Prng prng = new Prng(input.get("seed").asLong());
        double[] p = new double[m];
        for (int i = 0; i < m; i++) {
            if (real[i] == 1) {
                table.setText(REAL, i, "yes");
                table.mark(REAL, i, "path");
            }
            if (given.length > 0) {
                p[i] = given[i] / 10000.0;
            } else {
                Disagreements d = disagreements(input.get("tasks").asInt(), input.get("skill").asInt(),
                        real[i] == 1 ? input.get("lift").asInt() : 0, input.get("luck").asInt(), prng);
                table.set(OLD_ONLY, i, d.oldOnly());
                table.set(NEW_ONLY, i, d.newOnly());
                p[i] = signTest(d.oldOnly(), d.newOnly());
            }
            double percent = 100.0 * p[i];
            if (percent < 0.01) {
                table.setText(P_VALUE, i, "<.01");
            } else if (percent < 10.0) {
                table.setReal(P_VALUE, i, (int) (percent * 100.0 + 0.5) / 100.0); // two decimal places
            } else {
                table.set(P_VALUE, i, (int) (percent + 0.5));
            }
        }

        // Sort them, and draw each against its rank with the three lines it may be held to.
        List<Integer> order = byPValue(p);
        plane.path("uncorrected line", List.of(new double[] {0.0, 100.0 * alpha}, new double[] {m + 1.0, 100.0 * alpha}),
                false, "visited");
        plane.path("Bonferroni line",
                List.of(new double[] {0.0, 100.0 * alpha / m}, new double[] {m + 1.0, 100.0 * alpha / m}), false, "tree");
        plane.path("Benjamini-Hochberg line", List.of(new double[] {0.0, 0.0}, new double[] {m, 100.0 * alpha}), false,
                "pivot");
        int[] points = new int[m];
        int above = 0;
        for (int k = 1; k <= m; k++) {
            int i = order.get(k - 1);
            table.set(RANK, i, k);
            double height = 100.0 * p[i];
            if (height > top) {
                height = top;
                above++;
            }
            points[i] = plane.add(k, height, names.get(i), "dot");
            if (real[i] == 1) {
                plane.mark(points[i], "path");
            }
        }
        if (above > 0) {
            t.note("The " + above + " largest p-values are above the top of the chart and sit on its upper edge");
        }

        boolean[] plain = new boolean[m];
        for (int i = 0; i < m; i++) {
            plain[i] = within(p[i], m, m, alpha);
        }
        t.set("uncorrected", summary(declare(table, PLAIN, plain, real)));

        boolean[] bonferroni = new boolean[m];
        for (int i = 0; i < m; i++) {
            bonferroni[i] = within(p[i], 1, m, alpha);
        }
        t.set("Bonferroni", summary(declare(table, BONFERRONI, bonferroni, real)));

        int cutoff = hochbergCutoff(p, order, alpha, plane, points);
        t.set("Benjamini-Hochberg cutoff rank", cutoff);
        boolean[] hochberg = new boolean[m];
        int rescued = 0;
        for (int k = 1; k <= cutoff; k++) {
            int i = order.get(k - 1);
            hochberg[i] = true;
            if (!within(p[i], k, m, alpha)) {
                rescued++;
            }
        }
        t.set("Benjamini-Hochberg", summary(declare(table, HOCHBERG, hochberg, real)));
        if (cutoff == 0) {
            t.note("Walking down from the largest p-value, none is under the sloping line at its own rank: "
                    + "Benjamini-Hochberg declares nothing");
        } else if (rescued > 0) {
            t.note("The p-value at rank " + cutoff + " is the largest one under the sloping line, so everything up to rank "
                    + cutoff + " is declared, including " + rescued + " above the line at "
                    + (rescued == 1 ? "its" : "their") + " own rank");
        } else {
            t.note("The p-value at rank " + cutoff + " is the largest one under the sloping line, so the " + cutoff
                    + " smallest are declared");
        }
    }
}

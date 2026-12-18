// Paired bootstrap: two systems were scored pass or fail on the same eval tasks, and one passed more.
// To see how far that difference could be an accident of which tasks were in the set, draw a new set of
// the same size from the tasks, with replacement, many times, and recompute the difference each time. The
// spread of those differences gives a confidence interval, and the share of resamples in which the first
// system is ahead says how sure the ranking is. The unpaired version draws the tasks separately for each
// system, which throws away the fact that both met the same tasks. The outcomes are illustrative, made by
// a stated rule from the shared Prng.
package topics.agents;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.List;

public final class PairedBootstrap {
    private PairedBootstrap() {}

    private static final int BINS = 17; // bars of the histogram
    private static final int TASKS = 0, DRAWN = 1; // the columns of the outcomes table
    private static final int DETAILED = 4; // resamples shown one at a time

    /** What each system did on each task: 1 where it passed, else 0. */
    public record Outcomes(int[] a, int[] b) {}

    /**
     * The bounds of the middle 95% of the differences, in how many resamples A was ahead, and in how
     * many the two were level.
     */
    public record Spread(int lower, int upper, int ahead, int level) {}

    /**
     * Illustrative data, not measurements: every task has a difficulty from 0 to 99, and a system
     * passes it when its skill, moved up or down by as much as `luck`, is above the difficulty. Both
     * systems meet the same difficulty, which is what makes their outcomes go together.
     */
    public static Outcomes makeOutcomes(int tasks, int skillA, int skillB, int luck, Prng prng) {
        int[] a = new int[tasks];
        int[] b = new int[tasks];
        for (int task = 0; task < tasks; task++) {
            int difficulty = prng.nextInt(100);
            int luckA = prng.nextInt(2 * luck + 1) - luck;
            int luckB = prng.nextInt(2 * luck + 1) - luck;
            a[task] = skillA + luckA > difficulty ? 1 : 0;
            b[task] = skillB + luckB > difficulty ? 1 : 0;
        }
        return new Outcomes(a, b);
    }

    /**
     * The four numbers the table shows. Paired, the tasks sorted by what the two systems did: both
     * passed, only A, only B, both failed. Unpaired, each system on its own: A passed, A failed, B
     * passed, B failed.
     */
    public static int[] countOutcomes(int[] a, int[] b, boolean paired) {
        int[] counts = new int[4];
        for (int i = 0; i < a.length; i++) {
            if (paired) {
                counts[2 * (1 - a[i]) + (1 - b[i])]++;
            } else {
                counts[1 - a[i]]++;
                counts[3 - b[i]]++;
            }
        }
        return counts;
    }

    /**
     * Draw as many tasks as there are, with replacement, and count the outcomes among the draws, in the
     * order of {@link #countOutcomes}. Paired, both systems are scored on the same draws; unpaired, each
     * gets draws of its own.
     */
    public static int[] resample(int[] a, int[] b, boolean paired, Prng prng) {
        int n = a.length;
        int[] drawn = new int[4];
        for (int draw = 0; draw < n; draw++) {
            int i = prng.nextInt(n);
            if (paired) {
                drawn[2 * (1 - a[i]) + (1 - b[i])]++;
            } else {
                int j = prng.nextInt(n);
                drawn[1 - a[i]]++;
                drawn[3 - b[j]]++;
            }
        }
        return drawn;
    }

    /**
     * A's passes minus B's. Tasks both passed or both failed cancel, so paired it is "only A" minus
     * "only B".
     */
    public static int difference(int[] counts, boolean paired) {
        return paired ? counts[1] - counts[2] : counts[0] - counts[2];
    }

    /**
     * The bar a difference falls in: bar 0 starts at `low` and every bar is `width` tasks wide.
     * Differences beyond the ends go in the end bars.
     */
    public static int binOf(int value, int low, int width) {
        if (value < low) {
            return 0;
        }
        return Math.min((value - low) / width, BINS - 1);
    }

    /** Resample `resamples` times and summarise the differences. */
    public static Spread bootstrap(int[] a, int[] b, boolean paired, int resamples, int low, int width, Prng prng,
            TracedArray bars, TracedGrid outcomes, Tracer t) {
        int n = a.length;
        int[] tally = new int[2 * n + 1]; // tally[d + n] counts the resamples with difference d
        int[] heights = new int[BINS];
        int batch = Math.max(resamples / 10, 1);
        for (int r = 0; r < resamples; r++) {
            int[] drawn = resample(a, b, paired, prng);
            int d = difference(drawn, paired);
            tally[d + n]++;
            heights[binOf(d, low, width)]++;
            if (r < DETAILED) { // the first few, in full
                for (int row = 0; row < 4; row++) {
                    outcomes.set(row, DRAWN, drawn[row]);
                }
                t.set("difference in this resample", d);
            }
            if (r < DETAILED || (r + 1) % batch == 0 || r + 1 == resamples) {
                t.set("resamples", r + 1);
                for (int k = 0; k < BINS; k++) {
                    if (heights[k] != bars.peek(k)) {
                        bars.set(k, heights[k]);
                    }
                }
            }
        }
        // The middle 95%: step over the lowest and the highest 2.5% of the sorted differences.
        int skip = resamples * 25 / 1000;
        int lower = -n;
        int below = tally[0];
        while (below <= skip) {
            lower++;
            below += tally[lower + n];
        }
        int upper = n;
        int above = tally[2 * n];
        while (above <= skip) {
            upper--;
            above += tally[upper + n];
        }
        int ahead = 0;
        for (int d = 1; d <= n; d++) {
            ahead += tally[d + n];
        }
        return new Spread(lower, upper, ahead, tally[n]);
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Counts towards the difference");
        t.legend("pivot", "No difference");
        int n = input.get("tasks").asInt();
        boolean paired = input.get("paired").asBoolean();
        int resamples = input.get("resamples").asInt();
        int low = input.get("low").asInt();
        int width = input.get("bin").asInt();
        Prng prng = new Prng(input.get("seed").asLong());
        Outcomes made = makeOutcomes(n, input.get("skill_a").asInt(), input.get("skill_b").asInt(),
                input.get("luck").asInt(), prng);
        List<String> rows = paired
                ? List.of("both pass", "only A", "only B", "both fail")
                : List.of("A passes", "A fails", "B passes", "B fails");
        TracedGrid outcomes = t.table("outcomes", rows, List.of("tasks", "drawn"));
        int[] counts = countOutcomes(made.a(), made.b(), paired);
        for (int row = 0; row < 4; row++) {
            outcomes.set(row, TASKS, counts[row]);
        }
        outcomes.mark(paired ? 1 : 0, TASKS, "active");
        outcomes.mark(2, TASKS, "active");
        int observed = difference(counts, paired);
        t.set("observed difference", observed);
        TracedArray bars = t.array("differences", new int[BINS]);
        bars.mark(binOf(0, low, width), "pivot");
        t.note("Each bar counts the resamples whose difference falls in a range " + width
                + (width == 1 ? " task" : " tasks") + " wide. Bar 0 starts at " + low
                + ", and the marked bar holds a difference of zero");
        Spread spread = bootstrap(made.a(), made.b(), paired, resamples, low, width, prng, bars, outcomes, t);
        bars.range("95%", binOf(spread.lower(), low, width), binOf(spread.upper(), low, width));
        t.set("interval", spread.lower() + " to " + spread.upper());
        t.set("A ahead", spread.ahead());
        int passesA = paired ? counts[0] + counts[1] : counts[0];
        int passesB = paired ? counts[0] + counts[2] : counts[2];
        String verdict = spread.lower() <= 0 && 0 <= spread.upper()
                ? "the interval includes 0, so this eval cannot tell the two apart"
                : "the interval excludes 0, so the difference is unlikely to be an accident of the task set";
        t.note("A passes " + passesA + " of " + n + " tasks and B " + passesB + ": " + observed + " apart. In "
                + spread.ahead() + " of " + resamples + (paired ? " paired" : " unpaired") + " resamples A is ahead ("
                + spread.level() + " level), and 95% of the differences lie from " + spread.lower() + " to "
                + spread.upper() + " tasks: " + verdict);
    }
}

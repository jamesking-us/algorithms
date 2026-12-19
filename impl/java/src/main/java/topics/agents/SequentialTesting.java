// Sequential testing: compare two systems one task at a time with Wald's sequential probability ratio
// test. Only the tasks on which the two disagree carry evidence. Each one moves the log likelihood ratio
// between "B is no better" (B wins half the disagreements) and "B is better by the stated margin" up or
// down by a fixed step, and the test stops as soon as the ratio crosses a boundary set by the two error
// rates. The second mode shows the mistake this replaces: running an ordinary fixed-size test after every
// task and stopping the first time it says "significant". The outcomes are illustrative, made by a stated
// rule from the shared Prng.
package topics.agents;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.List;

public final class SequentialTesting {
    private SequentialTesting() {}

    private static final int ONLY_A = 1, ONLY_B = 2; // rows of the outcomes table, between "both pass" and "both fail"
    public static final int BETTER = 1, NO_BETTER = -1, UNDECIDED = 0; // how a test ends
    private static final int PEEKING = 0, ONCE = 1, SEQUENTIAL = 2; // the rows of the table of experiments
    private static final int FIXED_CAP = 600; // the largest fixed-size test searched for

    /** What the two systems did on one task: 1 for a pass, else 0. */
    public record Outcome(int a, int b) {}

    /** How a sequential test ended, the tasks it used, and how many disagreements went to A and to B. */
    public record Ended(int verdict, int tasks, int winsA, int winsB) {}

    /**
     * One experiment read three ways: the task at which a peeker stops (0 if never), whether one test
     * at the end calls B better, whether the sequential test does, and the p-value at the end.
     */
    public record Experiment(int stoppedAt, boolean once, boolean sequential, double pValue) {}

    /**
     * Illustrative data, not measurements: the task has a difficulty from 0 to 99, and a system passes
     * it when its skill, moved up or down by as much as `luck`, is above the difficulty.
     */
    public static Outcome runTask(int skillA, int skillB, int luck, Prng prng) {
        int difficulty = prng.nextInt(100);
        int luckA = prng.nextInt(2 * luck + 1) - luck;
        int luckB = prng.nextInt(2 * luck + 1) - luck;
        return new Outcome(skillA + luckA > difficulty ? 1 : 0, skillB + luckB > difficulty ? 1 : 0);
    }

    /**
     * The chance of k or more successes in n tries that each succeed with chance p: the sum of the
     * binomial terms from n down to k, each made from the one above it.
     */
    public static double upperTail(int n, int k, double p) {
        double term = 1.0;
        for (int i = 0; i < n; i++) {
            term *= p; // p^n, the chance that every try succeeds
        }
        double total = 0.0;
        for (int j = n; j >= k; j--) {
            total += term;
            term = term * j / (n - j + 1) * (1.0 - p) / p;
        }
        return total;
    }

    /**
     * The smallest number of disagreements at which a test planned in advance has the same two error
     * rates: it calls B better when B wins at least c of n, with c the smallest count that chance alone
     * reaches with probability at most alpha, and it must then catch a real margin with probability at
     * least 1 - beta. Returns 0 if none up to FIXED_CAP does.
     */
    public static int fixedSize(double p1, double alpha, double beta) {
        for (int n = 1; n <= FIXED_CAP; n++) {
            // Walk c down from n while the chance of c or more wins by luck stays within alpha.
            double nullTerm = 1.0;
            double realTerm = 1.0;
            for (int i = 0; i < n; i++) {
                nullTerm *= 0.5;
                realTerm *= p1;
            }
            double nullTail = 0.0;
            double power = 0.0;
            int c = n;
            while (c >= 0 && nullTail + nullTerm <= alpha) {
                nullTail += nullTerm;
                power += realTerm;
                nullTerm = nullTerm * c / (n - c + 1);
                realTerm = realTerm * c / (n - c + 1) * (1.0 - p1) / p1;
                c--;
            }
            if (power >= 1.0 - beta) {
                return n;
            }
        }
        return 0;
    }

    /** Wald's test between "B wins half the disagreements" and "B wins p1 of them". */
    public static final class Sprt {
        final double win; // what a disagreement B wins adds to the ratio
        final double loss; // what one A wins adds: a negative number
        final double accept; // at or above this: B is better
        final double reject; // at or below this: B is no better
        double ratio = 0.0;

        public Sprt(double p1, double alpha, double beta) {
            win = Fmath.log(p1 / 0.5);
            loss = Fmath.log((1.0 - p1) / 0.5);
            accept = Fmath.log((1.0 - beta) / alpha);
            reject = Fmath.log(beta / (1.0 - alpha));
        }

        /** Take in one task and say whether the test has ended. */
        public int update(int a, int b) {
            if (b > a) {
                ratio += win;
            } else if (a > b) {
                ratio += loss;
            }
            if (ratio >= accept) {
                return BETTER;
            }
            if (ratio <= reject) {
                return NO_BETTER;
            }
            return UNDECIDED;
        }
    }

    /** A probability to three decimal places, written the same way in every language. */
    public static String thousandths(double value) {
        int shown = (int) (value * 1000.0 + 0.5);
        String digits = Integer.toString(shown % 1000);
        while (digits.length() < 3) {
            digits = "0" + digits;
        }
        return shown / 1000 + "." + digits;
    }

    /** Run tasks until the ratio crosses a boundary or the limit is reached. */
    public static Ended sequentialTest(Sprt sprt, int limit, int skillA, int skillB, int luck, Prng prng,
            TracedGrid outcomes, TracedPlot chart) {
        int[] counts = new int[4];
        int verdict = UNDECIDED;
        int tasks = 0;
        while (tasks < limit && verdict == UNDECIDED) {
            Outcome o = runTask(skillA, skillB, luck, prng);
            tasks++;
            int row = 2 * (1 - o.a()) + (1 - o.b());
            counts[row]++;
            outcomes.set(row, 0, counts[row]);
            verdict = sprt.update(o.a(), o.b());
            chart.add("evidence", tasks, sprt.ratio);
        }
        return new Ended(verdict, tasks, counts[ONLY_A], counts[ONLY_B]);
    }

    private static void showSequential(Json input, Tracer t) {
        t.legend("active", "A disagreement: counts as evidence");
        double alpha = input.get("alpha").asInt() / 100.0;
        double beta = input.get("beta").asInt() / 100.0;
        double p1 = input.get("margin").asInt() / 100.0;
        int limit = input.get("limit").asInt();
        Sprt sprt = new Sprt(p1, alpha, beta);
        TracedGrid outcomes = t.table("outcomes", List.of("both pass", "only A", "only B", "both fail"), List.of("tasks"));
        outcomes.mark(ONLY_A, 0, "active");
        outcomes.mark(ONLY_B, 0, "active");
        TracedPlot chart = t.plot("log likelihood ratio", List.of("evidence", "B is better", "B is no better"), "task",
                "log likelihood ratio");
        chart.add("B is better", 0, sprt.accept);
        chart.add("B is better", limit, sprt.accept);
        chart.add("B is no better", 0, sprt.reject);
        chart.add("B is no better", limit, sprt.reject);
        chart.add("evidence", 0, 0.0);
        int planned = fixedSize(p1, alpha, beta);
        if (planned > 0) {
            t.set("a fixed-size test needs (disagreements)", planned);
        } else {
            t.set("a fixed-size test needs (disagreements)", "more than " + FIXED_CAP);
        }
        t.note("Each task only B passes moves the evidence up, each task only A passes moves it down further, and "
                + "a task both pass or both fail leaves it where it is. The test stops at the first line it reaches");
        Ended ended = sequentialTest(sprt, limit, input.get("skill_a").asInt(), input.get("skill_b").asInt(),
                input.get("luck").asInt(), new Prng(input.get("seed").asLong()), outcomes, chart);
        int tasks = ended.tasks();
        t.set("tasks used", tasks);
        t.set("disagreements used", ended.winsA() + ended.winsB());
        String split = ended.winsB() + " of the " + (ended.winsA() + ended.winsB()) + " disagreements went to B";
        if (ended.verdict() == BETTER) {
            t.set("verdict", "B is better");
            t.note("After " + tasks + " tasks " + split + " and the evidence crosses the upper line: stop and call B better");
        } else if (ended.verdict() == NO_BETTER) {
            t.set("verdict", "B is no better");
            t.note("After " + tasks + " tasks " + split
                    + " and the evidence crosses the lower line: stop and call B no better");
        } else {
            t.set("verdict", "undecided");
            t.note("The limit of " + limit + " tasks is reached with the evidence still between the lines: " + split
                    + ", too close to either claim to settle it");
        }
    }

    /** One experiment of `limit` tasks. With a chart, the p-value is drawn after every disagreement. */
    public static Experiment oneExperiment(int limit, int skillA, int skillB, int luck, double p1, double alpha,
            double beta, Prng prng, TracedPlot chart) {
        Sprt sprt = new Sprt(p1, alpha, beta);
        int sequential = UNDECIDED;
        int winsA = 0;
        int winsB = 0;
        int stoppedAt = 0;
        double pValue = 1.0;
        for (int task = 1; task <= limit; task++) {
            Outcome o = runTask(skillA, skillB, luck, prng);
            if (sequential == UNDECIDED) {
                sequential = sprt.update(o.a(), o.b());
            }
            if (o.a() == o.b()) {
                continue;
            }
            if (o.b() > o.a()) {
                winsB++;
            } else {
                winsA++;
            }
            // The ordinary test: how often would chance alone give B this many of the disagreements?
            pValue = upperTail(winsA + winsB, winsB, 0.5);
            if (chart != null) {
                chart.add("p-value", task, pValue);
            }
            if (stoppedAt == 0 && pValue < alpha) {
                stoppedAt = task;
            }
        }
        return new Experiment(stoppedAt, pValue < alpha, sequential == BETTER, pValue);
    }

    private static void showPeeking(Json input, Tracer t) {
        double alpha = input.get("alpha").asInt() / 100.0;
        double beta = input.get("beta").asInt() / 100.0;
        double p1 = input.get("margin").asInt() / 100.0;
        int limit = input.get("limit").asInt();
        int experiments = input.get("experiments").asInt();
        int skillA = input.get("skill_a").asInt();
        int skillB = input.get("skill_b").asInt();
        int luck = input.get("luck").asInt();
        Prng prng = new Prng(input.get("seed").asLong());
        TracedPlot first = t.plot("p-value in experiment 1", List.of("p-value", "threshold"), "task", "p-value");
        first.add("threshold", 0, alpha);
        first.add("threshold", limit, alpha);
        TracedGrid declared = t.table("experiments that call B better",
                List.of("peek after every task", "one test at the end", "sequential test"), List.of("count", "percent"));
        TracedPlot rate = t.plot("called better (percent of experiments)", List.of("peeking", "one test", "sequential"),
                "experiments", "percent");
        int[] counts = new int[3];
        int[] shown = {-1, -1, -1};
        int batch = Math.max(experiments / 15, 1);
        for (int e = 1; e <= experiments; e++) {
            Experiment x = oneExperiment(limit, skillA, skillB, luck, p1, alpha, beta, prng, e == 1 ? first : null);
            if (e == 1 && x.stoppedAt() > 0) {
                t.note("Experiment 1: after task " + x.stoppedAt() + " the p-value is below " + thousandths(alpha)
                        + ". Someone who checks after every task stops here and reports that B is better. Left to run, "
                        + "the same experiment ends with p = " + thousandths(x.pValue()));
            } else if (e == 1) {
                t.note("Experiment 1: the p-value never drops below " + thousandths(alpha)
                        + ", so checking after every task changes nothing this time. It ends with p = "
                        + thousandths(x.pValue()));
            }
            if (x.stoppedAt() > 0) {
                counts[PEEKING]++;
            }
            if (x.once()) {
                counts[ONCE]++;
            }
            if (x.sequential()) {
                counts[SEQUENTIAL]++;
            }
            if (e == 1 || e % batch == 0 || e == experiments) {
                t.set("experiments", e);
                for (int row = 0; row < 3; row++) {
                    if (counts[row] != shown[row]) {
                        declared.set(row, 0, counts[row]);
                        shown[row] = counts[row];
                    }
                }
                rate.add("peeking", e, 100.0 * counts[PEEKING] / e);
                rate.add("one test", e, 100.0 * counts[ONCE] / e);
                rate.add("sequential", e, 100.0 * counts[SEQUENTIAL] / e);
            }
        }
        for (int row = 0; row < 3; row++) {
            declared.set(row, 1, (200 * counts[row] + experiments) / (2 * experiments));
        }
        boolean same = skillA == skillB;
        t.note("Of " + experiments + " experiments, checking after every task calls B better in " + counts[PEEKING]
                + ", one test at the end in " + counts[ONCE] + " and the sequential test in " + counts[SEQUENTIAL] + ". "
                + (same
                        ? "The two systems are the same, so every one of those is a false alarm"
                        : "The two systems really differ here, so these are not all false alarms"));
    }

    public static void run(Json input, Tracer t) {
        if (input.get("mode").asString().equals("peeking")) {
            showPeeking(input, t);
        } else {
            showSequential(input, t);
        }
    }
}

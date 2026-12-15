// Calibrating an LLM judge: compare the judge's pass/fail labels with a human's on the same items. Count
// the four combinations in a confusion matrix, then compute raw agreement (the share of items where the two
// agree) and Cohen's kappa, which asks how much of that agreement is more than two labellers with these
// pass rates would reach by chance.
package topics.agents;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class JudgeAgreement {
    private JudgeAgreement() {}

    private static final int HUMAN = 0; // the rows of the table of labels
    private static final int JUDGE = 1;
    private static final int PASS = 0; // rows and columns of the confusion matrix
    private static final int FAIL = 1;

    /** Raw agreement, the agreement expected by chance, and Cohen's kappa. */
    public record Agreement(double observed, double expected, double kappa) {}

    /**
     * A stand-in for a model judging each item: it gives the human's label, except that it turns a pass
     * into a fail with probability passToFail percent and a fail into a pass with failToPass percent.
     */
    public static int[] biasedJudge(int[] human, int passToFail, int failToPass, Prng prng) {
        int[] judge = new int[human.length];
        for (int item = 0; item < human.length; item++) {
            int label = human[item];
            boolean flip = prng.nextInt(100) < (label == 1 ? passToFail : failToPass);
            judge[item] = flip ? 1 - label : label;
        }
        return judge;
    }

    /** Count the items by (human label, judge label). Rows are the human's label, columns the judge's. */
    public static int[][] confusion(TracedGrid labels, TracedGrid matrix) {
        int[][] counts = new int[2][2];
        for (int item = 0; item < labels.cols(); item++) {
            int human = labels.get(HUMAN, item) == 1 ? PASS : FAIL;
            int judge = labels.get(JUDGE, item) == 1 ? PASS : FAIL;
            counts[human][judge]++;
            matrix.set(human, judge, counts[human][judge]);
        }
        return counts;
    }

    /**
     * Raw agreement, the agreement expected by chance, and Cohen's kappa. Kappa is 0 when both labellers
     * always give the same single label, where the formula would divide by zero.
     */
    public static Agreement agreement(int[][] counts) {
        int n = counts[0][0] + counts[0][1] + counts[1][0] + counts[1][1];
        int agree = counts[0][0] + counts[1][1];
        int humanPass = counts[0][0] + counts[0][1];
        int judgePass = counts[0][0] + counts[1][0];
        // By chance both say pass with probability (humanPass / n) * (judgePass / n), and likewise for fail.
        int chance = humanPass * judgePass + (n - humanPass) * (n - judgePass); // times n * n
        double observed = (double) agree / n;
        double expected = (double) chance / (n * n);
        if (chance == n * n) {
            return new Agreement(observed, expected, 0.0);
        }
        return new Agreement(observed, expected, (double) (agree * n - chance) / (n * n - chance));
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Agree");
        t.legend("rejected", "Disagree");
        int[] human = input.get("human").asIntArray();
        int[] judge;
        if (input.has("judge")) {
            judge = input.get("judge").asIntArray();
        } else {
            judge = biasedJudge(human, input.get("pass_to_fail").asInt(), input.get("fail_to_pass").asInt(),
                    new Prng(input.get("seed").asLong()));
        }
        int n = human.length;
        List<String> columns = new ArrayList<>();
        for (int i = 1; i <= n; i++) {
            columns.add(String.valueOf(i));
        }
        TracedGrid labels = t.table("labels", List.of("human", "judge"), columns);
        for (int item = 0; item < n; item++) {
            labels.set(HUMAN, item, human[item]);
            labels.set(JUDGE, item, judge[item]);
            labels.mark(JUDGE, item, judge[item] == human[item] ? "done" : "rejected");
        }
        TracedGrid matrix = t.table("confusion matrix", List.of("human: pass", "human: fail"),
                List.of("judge: pass", "judge: fail"));
        for (int row = 0; row < 2; row++) {
            for (int column = 0; column < 2; column++) {
                matrix.set(row, column, 0);
                matrix.mark(row, column, row == column ? "done" : "rejected");
            }
        }
        int[][] counts = confusion(labels, matrix);
        Agreement result = agreement(counts);
        t.set("raw agreement", result.observed());
        t.set("agreement by chance", result.expected());
        t.set("kappa", result.kappa());
        int agree = counts[PASS][PASS] + counts[FAIL][FAIL];
        t.note("The judge agrees with the human on " + agree + " of " + n + " items. Labellers who pass "
                + (counts[PASS][PASS] + counts[PASS][FAIL]) + " and " + (counts[PASS][PASS] + counts[FAIL][PASS])
                + " of " + n + " would agree on about " + (int) (result.expected() * n + 0.5) + " by chance alone");
        if (counts[FAIL][PASS] > counts[PASS][FAIL]
                && counts[FAIL][PASS] * 2 >= counts[FAIL][PASS] + counts[FAIL][FAIL]) {
            t.note("The judge is lenient: it passes " + counts[FAIL][PASS] + " of the "
                    + (counts[FAIL][PASS] + counts[FAIL][FAIL]) + " items the human failed");
        }
    }
}

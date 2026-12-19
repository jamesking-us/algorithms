// Item response theory, one-parameter (Rasch) model: every system has an ability and every task a
// difficulty, on one scale, and the chance that a system passes a task is sigmoid(ability - difficulty).
// Fit both sets of numbers to a pass/fail matrix by gradient ascent on the log likelihood, then sort the
// matrix by them. A system is judged by which tasks it passed, not only by how many, so systems that ran
// different tasks can be compared. The matrix is invented; the fit is real.
package topics.agents;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ItemResponseTheory {
    private ItemResponseTheory() {}

    public static final int NOT_RUN = -1; // a cell of the matrix for a task the system was not given
    public static final double RATE = 0.2;
    private static final int EPOCHS = 400;
    public static final double LIMIT = 5.0; // abilities and difficulties are kept within -LIMIT..LIMIT
    private static final int[] SHOWN = {1, 2, 5, 10, 20, 50, 100, 200, 400}; // epochs after which the table is brought up to date
    private static final double SURPRISE = 0.8; // a result is surprising when the model gave it less than 1 - SURPRISE

    /** The fitted numbers. */
    public record Fitted(double[] ability, double[] difficulty) {}

    /** The number to two decimal places, written the same way in every language. */
    public static String decimal(double value) {
        int hundredths = (int) (Math.abs(value) * 100.0 + 0.5);
        String text = hundredths / 100 + "." + hundredths % 100 / 10 + hundredths % 10;
        return value < 0.0 && hundredths > 0 ? "-" + text : text;
    }

    private static double clamp(double value) {
        if (value > LIMIT) {
            return LIMIT;
        }
        if (value < -LIMIT) {
            return -LIMIT;
        }
        return value;
    }

    /**
     * The log of the probability the model gives to the whole matrix: the sum, over every result, of
     * the log of the probability it gave to what happened.
     */
    public static double logLikelihood(int[][] results, double[] ability, double[] difficulty) {
        double total = 0.0;
        for (int s = 0; s < ability.length; s++) {
            for (int k = 0; k < difficulty.length; k++) {
                if (results[s][k] == NOT_RUN) {
                    continue;
                }
                double z = ability[s] - difficulty[k];
                double margin = results[s][k] == 1 ? z : -z;
                total -= Fmath.log(1.0 + Fmath.exp(-margin));
            }
        }
        return total;
    }

    /**
     * One step of gradient ascent. The slope of the log likelihood in an ability is the system's
     * passes minus the passes the model expected of it; in a difficulty it is the same for the task
     * with the sign turned round.
     */
    public static void step(int[][] results, double[] ability, double[] difficulty) {
        double[] slopeAbility = new double[ability.length];
        double[] slopeDifficulty = new double[difficulty.length];
        for (int s = 0; s < ability.length; s++) {
            for (int k = 0; k < difficulty.length; k++) {
                if (results[s][k] == NOT_RUN) {
                    continue;
                }
                double error = results[s][k] - Fmath.sigmoid(ability[s] - difficulty[k]);
                slopeAbility[s] += error;
                slopeDifficulty[k] -= error;
            }
        }
        for (int s = 0; s < ability.length; s++) {
            ability[s] = clamp(ability[s] + RATE * slopeAbility[s]);
        }
        for (int k = 0; k < difficulty.length; k++) {
            difficulty[k] = clamp(difficulty[k] + RATE * slopeDifficulty[k]);
        }
    }

    /** Fit abilities and difficulties, both starting at zero. */
    public static Fitted fit(int[][] results, TracedGrid table, TracedPlot chart, Tracer t) {
        int systems = results.length;
        int tasks = results[0].length;
        double[] ability = new double[systems];
        double[] difficulty = new double[tasks];
        chart.add("log likelihood", 0, logLikelihood(results, ability, difficulty));
        int shown = 0;
        for (int epoch = 1; epoch <= EPOCHS; epoch++) {
            step(results, ability, difficulty);
            if (epoch <= 10 || epoch % 20 == 0) {
                chart.add("log likelihood", epoch, logLikelihood(results, ability, difficulty));
            }
            if (shown < SHOWN.length && epoch == SHOWN[shown]) {
                shown++;
                t.set("epoch", epoch);
                for (int s = 0; s < systems; s++) {
                    table.setReal(s, tasks + 1, rounded(ability[s]));
                }
                for (int k = 0; k < tasks; k++) {
                    table.setReal(systems, k, rounded(difficulty[k]));
                }
            }
        }
        return new Fitted(ability, difficulty);
    }

    /** The value to two decimal places, for a cell. */
    public static double rounded(double value) {
        int hundredths = (int) (Math.abs(value) * 100.0 + 0.5);
        return value < 0.0 ? -hundredths / 100.0 : hundredths / 100.0;
    }

    /**
     * How badly task k fits: the squared surprises of its results, divided by what the model expects
     * them to add up to. About 1 is what the model predicts; well above it means the task's results go
     * against the order the other tasks agree on.
     */
    public static double misfit(int[][] results, double[] ability, double[] difficulty, int k) {
        double surprise = 0.0;
        double expected = 0.0;
        for (int s = 0; s < ability.length; s++) {
            if (results[s][k] == NOT_RUN) {
                continue;
            }
            double p = Fmath.sigmoid(ability[s] - difficulty[k]);
            surprise += (results[s][k] - p) * (results[s][k] - p);
            expected += p * (1.0 - p);
        }
        return expected > 0.0 ? surprise / expected : 0.0;
    }

    /** Positions in order of value, largest first; of two equal ones the earlier position first. */
    public static List<Integer> descending(double[] values) {
        List<Integer> order = new ArrayList<>();
        for (int i = 0; i < values.length; i++) {
            int place = order.size();
            while (place > 0 && values[order.get(place - 1)] < values[i]) {
                place--;
            }
            order.add(place, i);
        }
        return order;
    }

    /** '1' is a pass, '0' a fail and '.' a task the system was not given. */
    public static int[][] readMatrix(Json rows) {
        int[][] results = new int[rows.size()][];
        for (int s = 0; s < rows.size(); s++) {
            String row = rows.get(s).asString();
            results[s] = new int[row.length()];
            for (int k = 0; k < row.length(); k++) {
                char ch = row.charAt(k);
                results[s][k] = ch == '1' ? 1 : ch == '0' ? 0 : NOT_RUN;
            }
        }
        return results;
    }

    /**
     * The matrix as the rows of a table, as JSON, in the given order, with a spare column for the
     * abilities and a spare row for the difficulties.
     */
    private static List<String> cells(int[][] results, List<Integer> systemOrder, List<Integer> taskOrder) {
        List<String> rows = new ArrayList<>();
        for (int s : systemOrder) {
            List<String> row = new ArrayList<>();
            for (int k : taskOrder) {
                row.add(results[s][k] == NOT_RUN ? "null" : Integer.toString(results[s][k]));
            }
            row.add("null");
            row.add("null");
            rows.add("[" + String.join(", ", row) + "]");
        }
        rows.add(emptyRow(taskOrder.size() + 2));
        return rows;
    }

    private static String emptyRow(int cols) {
        List<String> row = new ArrayList<>();
        for (int c = 0; c < cols; c++) {
            row.add("null");
        }
        return "[" + String.join(", ", row) + "]";
    }

    /** The table described by rows of cells and the two sets of labels. */
    private static Json spec(List<String> rows, List<String> rowLabels, List<String> colLabels) {
        List<String> quotedRows = new ArrayList<>();
        for (String label : rowLabels) {
            quotedRows.add("\"" + label + "\"");
        }
        List<String> quotedCols = new ArrayList<>();
        for (String label : colLabels) {
            quotedCols.add("\"" + label + "\"");
        }
        return Json.parse("{\"values\": [" + String.join(", ", rows) + "], \"row_labels\": ["
                + String.join(", ", quotedRows) + "], \"col_labels\": [" + String.join(", ", quotedCols) + "]}");
    }

    private static List<Integer> inOrder(int count) {
        List<Integer> order = new ArrayList<>();
        for (int i = 0; i < count; i++) {
            order.add(i);
        }
        return order;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Pass");
        t.legend("target", "Surprising result");
        t.legend("frontier", "Stopped at the limit");
        t.legend("pivot", "Fits badly");
        List<String> names = new ArrayList<>();
        for (Json name : input.get("systems").asList()) {
            names.add(name.asString());
        }
        int[][] results = readMatrix(input.get("matrix"));
        int systems = results.length;
        int tasks = results[0].length;
        List<String> taskNames = new ArrayList<>();
        for (int k = 0; k < tasks; k++) {
            taskNames.add("t" + (k + 1));
        }
        List<String> rowLabels = new ArrayList<>(names);
        rowLabels.add("difficulty");
        List<String> colLabels = new ArrayList<>(taskNames);
        colLabels.add("passed");
        colLabels.add("ability");
        TracedGrid table = t.grid("results", spec(cells(results, inOrder(systems), inOrder(tasks)), rowLabels, colLabels));
        int[] passed = new int[systems];
        int[] given = new int[systems];
        for (int s = 0; s < systems; s++) {
            for (int k = 0; k < tasks; k++) {
                if (results[s][k] != NOT_RUN) {
                    given[s]++;
                    passed[s] += results[s][k];
                }
            }
            table.setText(s, tasks, passed[s] + "/" + given[s]);
        }
        TracedPlot chart = t.plot("log likelihood", List.of("log likelihood"), "epoch", "log likelihood");
        Fitted f = fit(results, table, chart, t);
        double[] ability = f.ability();
        double[] difficulty = f.difficulty();

        // The same matrix, strongest system at the top and easiest task on the left.
        List<Integer> systemOrder = descending(ability);
        double[] ease = new double[tasks];
        for (int k = 0; k < tasks; k++) {
            ease[k] = -difficulty[k];
        }
        List<Integer> taskOrder = descending(ease);
        List<String> values = cells(results, systemOrder, taskOrder);
        values.add(emptyRow(tasks + 2));
        List<String> sortedRows = new ArrayList<>();
        for (int s : systemOrder) {
            sortedRows.add(names.get(s));
        }
        sortedRows.add("difficulty");
        sortedRows.add("misfit");
        List<String> sortedCols = new ArrayList<>();
        for (int k : taskOrder) {
            sortedCols.add(taskNames.get(k));
        }
        sortedCols.add("passed");
        sortedCols.add("ability");
        TracedGrid ordered = t.grid("sorted", spec(values, sortedRows, sortedCols));
        List<String> stopped = new ArrayList<>();
        for (int r = 0; r < systems; r++) {
            int s = systemOrder.get(r);
            ordered.setText(r, tasks, passed[s] + "/" + given[s]);
            ordered.setReal(r, tasks + 1, rounded(ability[s]));
            if (ability[s] >= LIMIT || ability[s] <= -LIMIT) {
                ordered.mark(r, tasks + 1, "frontier");
                stopped.add(names.get(s));
            }
            for (int c = 0; c < tasks; c++) {
                int k = taskOrder.get(c);
                if (results[s][k] == NOT_RUN) {
                    continue;
                }
                double p = Fmath.sigmoid(ability[s] - difficulty[k]);
                if ((results[s][k] == 1 && p < 1.0 - SURPRISE) || (results[s][k] == 0 && p > SURPRISE)) {
                    ordered.mark(r, c, "target");
                } else if (results[s][k] == 1) {
                    ordered.mark(r, c, "done");
                }
            }
        }
        int worst = -1; // the column of the task that fits worst
        double worstFit = 0.0;
        for (int c = 0; c < tasks; c++) {
            int k = taskOrder.get(c);
            ordered.setReal(systems, c, rounded(difficulty[k]));
            if (difficulty[k] >= LIMIT || difficulty[k] <= -LIMIT) {
                ordered.mark(systems, c, "frontier");
                stopped.add(taskNames.get(k));
            }
            double fitK = misfit(results, ability, difficulty, k);
            ordered.setReal(systems + 1, c, rounded(fitK));
            if (fitK > worstFit) {
                worst = c;
                worstFit = fitK;
            }
        }
        t.set("log likelihood", rounded(logLikelihood(results, ability, difficulty)));
        if (!stopped.isEmpty()) {
            t.note("No finite value fits " + String.join(", ", stopped)
                    + ": every result there is the same, so the likelihood keeps rising as the estimate runs off, and "
                    + "the fit stops it at the limit of " + decimal(LIMIT));
        }
        if (worstFit > 2.0) {
            ordered.mark(systems + 1, worst, "pivot");
            t.note(taskNames.get(taskOrder.get(worst)) + " fits badly (misfit " + decimal(worstFit)
                    + "): its passes and fails run against the order the other tasks agree on, which is what a wrong "
                    + "answer key or a broken grader looks like");
        }
        // Two systems with the same raw score that the model ranks furthest apart.
        int first = -1;
        int second = -1;
        double gap = 0.5;
        for (int a = 0; a < systems; a++) {
            for (int b = 0; b < systems; b++) {
                if (passed[a] == passed[b] && given[a] == given[b] && ability[a] - ability[b] > gap) {
                    first = a;
                    second = b;
                    gap = ability[a] - ability[b];
                }
            }
        }
        if (first >= 0) {
            t.note(names.get(first) + " and " + names.get(second) + " both passed " + passed[first] + " of "
                    + given[first] + " tasks, but " + names.get(first) + " was given harder ones: ability "
                    + decimal(ability[first]) + " against " + decimal(ability[second]));
        }
    }
}

// Automated program repair by generate and validate: run the tests and record which lines each one
// executes, rank the lines by how much more often they run in failing tests than in passing ones, then try
// small changes at the most suspicious lines (another operator, a constant moved by one) and keep the first
// changed program that passes every test.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

public final class AutomatedProgramRepair {
    private AutomatedProgramRepair() {}

    // The columns of the program table.
    static final int WHEN = 0;
    static final int RESULT = 1;
    static final int LEFT = 2;
    static final int OP = 3;
    static final int RIGHT = 4;

    record Test(int[] args, int expect) {}

    /** What one run of the program did: the last value assigned and, for every line, whether it ran. */
    record Outcome(int last, boolean[] ran) {}

    /** One small change: put `text` in a column of a line. */
    record Patch(int line, int column, String text) {}

    /** The near relatives of an operator: what a slip of the hand might have typed instead. */
    private static List<String> swaps(String op) {
        switch (op) {
            case "<":
                return List.of("<=", ">=");
            case "<=":
                return List.of("<", ">");
            case ">":
                return List.of(">=", "<=");
            case ">=":
                return List.of(">", "<");
            case "==":
                return List.of("!=");
            case "!=":
                return List.of("==");
            case "+":
                return List.of("-");
            case "-":
                return List.of("+");
            case "*":
                return List.of("+");
            default:
                return List.of();
        }
    }

    /** Constants are written as digits, perhaps with a minus sign; anything else names a variable. */
    private static boolean isNumber(String text) {
        return text.charAt(0) == '-' || (text.charAt(0) >= '0' && text.charAt(0) <= '9');
    }

    private static int value(Map<String, Integer> values, String text) {
        return isNumber(text) ? Integer.parseInt(text) : values.getOrDefault(text, 0);
    }

    /**
     * Run the program on one input. Each line is [when, result, left, op, right]: it sets `result` to
     * `left op right`, but only if `when` is empty, names a variable that is not 0, or is "!" and a
     * variable that is 0.
     */
    static Outcome execute(String[][] program, List<String> names, int[] args) {
        Map<String, Integer> values = new HashMap<>();
        for (int k = 0; k < names.size(); k++) {
            values.put(names.get(k), args[k]);
        }
        int last = 0;
        boolean[] ran = new boolean[program.length];
        for (int at = 0; at < program.length; at++) {
            String[] line = program[at];
            String when = line[WHEN];
            if (!when.isEmpty()
                    && (when.charAt(0) == '!' ? value(values, when.substring(1)) != 0 : value(values, when) == 0)) {
                continue;
            }
            ran[at] = true;
            int left = value(values, line[LEFT]);
            int right = value(values, line[RIGHT]);
            switch (line[OP]) {
                case "+":
                    last = left + right;
                    break;
                case "-":
                    last = left - right;
                    break;
                case "*":
                    last = left * right;
                    break;
                case "<":
                    last = left < right ? 1 : 0;
                    break;
                case "<=":
                    last = left <= right ? 1 : 0;
                    break;
                case ">":
                    last = left > right ? 1 : 0;
                    break;
                case ">=":
                    last = left >= right ? 1 : 0;
                    break;
                case "==":
                    last = left == right ? 1 : 0;
                    break;
                default:
                    last = left != right ? 1 : 0;
                    break;
            }
            values.put(line[RESULT], last);
        }
        return new Outcome(last, ran);
    }

    /**
     * The Tarantula score of a line, in percent: the share of the failing tests that run it, against
     * that share plus the share of the passing tests that run it. 0 if no failing test runs the line.
     */
    static int suspiciousness(int failedHere, int failed, int passedHere, int passed) {
        if (failedHere == 0) {
            return 0;
        }
        if (passedHere == 0) {
            return 100;
        }
        return 100 * failedHere * passed / (failedHere * passed + passedHere * failed);
    }

    /**
     * Every small change to try on one line: the operator replaced by each of its near relatives,
     * then each constant moved up and down by one.
     */
    static List<Patch> patchesAt(int at, String[] line) {
        List<Patch> changes = new ArrayList<>();
        for (String other : swaps(line[OP])) {
            changes.add(new Patch(at, OP, other));
        }
        for (int column : new int[] {LEFT, RIGHT}) {
            if (isNumber(line[column])) {
                changes.add(new Patch(at, column, String.valueOf(Integer.parseInt(line[column]) + 1)));
                changes.add(new Patch(at, column, String.valueOf(Integer.parseInt(line[column]) - 1)));
            }
        }
        return changes;
    }

    /** The number of the first test the program fails, or -1 if it passes them all. */
    private static int firstFailure(String[][] program, List<String> names, List<Test> tests) {
        for (int k = 0; k < tests.size(); k++) {
            if (execute(program, names, tests.get(k).args()).last() != tests.get(k).expect()) {
                return k;
            }
        }
        return -1;
    }

    /** Run every test, record the lines it executes, and score each line. Returns the scores. */
    private static int[] localise(String[][] program, List<String> names, List<Test> tests, TracedGrid spectrum) {
        int failed = 0;
        int[] failedHere = new int[program.length];
        int[] passedHere = new int[program.length];
        for (int k = 0; k < tests.size(); k++) {
            Outcome outcome = execute(program, names, tests.get(k).args());
            boolean fails = outcome.last() != tests.get(k).expect();
            failed += fails ? 1 : 0;
            spectrum.setText(0, k, fails ? "fail" : "pass");
            spectrum.mark(0, k, fails ? "target" : "done");
            for (int at = 0; at < program.length; at++) {
                if (outcome.ran()[at]) {
                    spectrum.setText(at + 1, k, "ran");
                    if (fails) {
                        failedHere[at]++;
                    } else {
                        passedHere[at]++;
                    }
                }
            }
        }
        int[] scores = new int[program.length];
        for (int at = 0; at < program.length; at++) {
            scores[at] = suspiciousness(failedHere[at], failed, passedHere[at], tests.size() - failed);
            spectrum.set(at + 1, tests.size(), scores[at]);
        }
        return scores;
    }

    /** The lines some failing test runs, most suspicious first; equal scores keep the order of the program. */
    private static List<Integer> bySuspicion(int[] scores) {
        List<Integer> order = new ArrayList<>();
        for (int at = 0; at < scores.length; at++) {
            if (scores[at] > 0) {
                order.add(at);
            }
        }
        for (int i = 1; i < order.size(); i++) { // insertion sort: stable, and the list is short
            int j = i;
            while (j > 0 && scores[order.get(j - 1)] < scores[order.get(j)]) {
                int moved = order.get(j);
                order.set(j, order.get(j - 1));
                order.set(j - 1, moved);
                j--;
            }
        }
        return order;
    }

    /**
     * Try the changes line by line in order of suspicion; validate each by running the tests. The first
     * change that passes them all is left in the program and returned; null if none does.
     */
    private static Patch repair(String[][] program, List<String> names, List<Test> tests, int[] scores, TracedGrid code,
            TracedGrid spectrum, TracedGrid tried, Tracer t) {
        int count = tests.size();
        int attempts = 0;
        for (int at : bySuspicion(scores)) {
            spectrum.mark(at + 1, count, "pivot");
            for (Patch patch : patchesAt(at, program[at])) {
                int column = patch.column();
                String original = program[at][column];
                program[at][column] = patch.text(); // make the candidate
                code.setText(at, column, patch.text());
                code.mark(at, column, "pivot");
                attempts++;
                int row = tried.addRow(attempts + ": line " + (at + 1) + ", " + original + " to " + patch.text());
                int failed = firstFailure(program, names, tests);
                int last = failed < 0 ? count - 1 : failed;
                for (int k = 0; k <= last; k++) { // a run stops at the first failing test
                    tried.setText(row, k, k == failed ? "fail" : "pass");
                }
                t.set("candidates", attempts);
                if (failed < 0) {
                    tried.setText(row, count, "keep");
                    tried.mark(row, count, "path");
                    code.mark(at, column, "path");
                    return patch;
                }
                tried.setText(row, count, "drop");
                program[at][column] = original; // and put the code back
                code.setText(at, column, original);
                code.mark(at, column, "idle");
            }
            spectrum.mark(at + 1, count, "visited");
        }
        return null;
    }

    private static String testLabel(Test test) {
        StringBuilder text = new StringBuilder("f(");
        for (int k = 0; k < test.args().length; k++) {
            text.append(k > 0 ? ", " : "").append(test.args()[k]);
        }
        return text.append(") = ").append(test.expect()).toString();
    }

    private static List<Test> testsOf(Json list) {
        List<Test> tests = new ArrayList<>();
        for (Json item : list.asList()) {
            tests.add(new Test(item.get("args").asIntArray(), item.get("expect").asInt()));
        }
        return tests;
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "Failing");
        t.legend("done", "Passing");
        t.legend("pivot", "Being changed");
        t.legend("visited", "No fix here");
        t.legend("path", "Patch");
        List<Json> rows = input.get("program").asList();
        String[][] program = new String[rows.size()][];
        String[][] given = new String[rows.size()][];
        for (int at = 0; at < program.length; at++) {
            List<Json> row = rows.get(at).asList();
            program[at] = new String[row.size()];
            for (int column = 0; column < program[at].length; column++) {
                program[at][column] = row.get(column).asString();
            }
            given[at] = program[at].clone();
        }
        List<String> names = new ArrayList<>();
        for (Json name : input.get("inputs").asList()) {
            names.add(name.asString());
        }
        List<Test> tests = testsOf(input.get("tests"));
        List<Test> heldOut = testsOf(input.get("held_out"));
        List<String> lines = new ArrayList<>();
        for (int at = 0; at < program.length; at++) {
            lines.add("line " + (at + 1));
        }
        TracedGrid code = t.table("program", lines, List.of("when", "result", "left", "op", "right"));
        for (int at = 0; at < program.length; at++) {
            for (int column = 0; column < program[at].length; column++) {
                if (!program[at][column].isEmpty()) {
                    code.setText(at, column, program[at][column]);
                }
            }
        }
        List<String> labels = new ArrayList<>();
        for (Test test : tests) {
            labels.add(testLabel(test));
        }
        List<String> spectrumRows = new ArrayList<>(List.of("verdict"));
        spectrumRows.addAll(lines);
        List<String> spectrumColumns = new ArrayList<>(labels);
        spectrumColumns.add("suspicion");
        TracedGrid spectrum = t.table("spectrum", spectrumRows, spectrumColumns);
        int[] scores = localise(program, names, tests, spectrum);
        if (firstFailure(program, names, tests) < 0) {
            t.note("The program passes all " + tests.size() + " tests: there is nothing to repair");
            return;
        }
        t.note("Lines that failing tests run and passing tests do not are the most suspicious. "
                + "Try small changes there first");
        List<String> patchColumns = new ArrayList<>(labels);
        patchColumns.add("verdict");
        TracedGrid tried = t.table("patches", List.of(), patchColumns);
        Patch patch = repair(program, names, tests, scores, code, spectrum, tried, t);
        if (patch == null) {
            t.note("No single small change passes every test: the fix is outside what this search can try");
            return;
        }
        t.note("Line " + (patch.line() + 1) + " with " + given[patch.line()][patch.column()] + " changed to " + patch.text()
                + " passes all " + tests.size() + " tests");
        for (Test test : heldOut) {
            int result = execute(program, names, test.args()).last();
            if (result != test.expect()) {
                t.note("But on a test that was held back, " + testLabel(test) + ", the patched program gives " + result
                        + ": the patch fits the tests, not the intent");
                return;
            }
        }
        if (!heldOut.isEmpty()) {
            int count = heldOut.size();
            t.note("It also passes the " + count + (count == 1 ? " test that was" : " tests that were") + " held back");
        }
    }
}

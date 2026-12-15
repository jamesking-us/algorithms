// Mutation testing: to find out how good a test suite is, break the code on purpose and see whether the
// tests notice. Each mutant is the function with one small change: one operator swapped or one constant
// moved by one. A mutant is killed if some test fails on it, and survives if every test still passes; the
// share of mutants killed is the mutation score.
package topics.agents;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

public final class MutationTesting {
    private MutationTesting() {}

    private static final int RESULT = 0; // the columns of the program table
    private static final int LEFT = 1;
    private static final int OP = 2;
    private static final int RIGHT = 3;
    private static final int ELSE = 4;

    /** One test: the arguments and the value the function should return. */
    public record Test(int[] args, int expect) {}

    /** One change to try: put the text in this line and column. */
    public record Change(int line, int column, String text) {}

    /** How many mutants were killed, and how many there were. */
    public record Score(int killed, int total) {}

    /** The near relatives each operator is swapped for. */
    private static List<String> swaps(String op) {
        return switch (op) {
            case "<" -> List.of("<=", ">=");
            case "<=" -> List.of("<", ">");
            case ">" -> List.of(">=", "<=");
            case ">=" -> List.of(">", "<");
            case "==" -> List.of("!=");
            case "!=" -> List.of("==");
            case "+" -> List.of("-");
            case "-" -> List.of("+");
            case "*" -> List.of("+");
            default -> List.of();
        };
    }

    /** Constants are written as digits, perhaps with a minus sign; anything else names a variable. */
    private static boolean isNumber(String text) {
        return text.charAt(0) == '-' || (text.charAt(0) >= '0' && text.charAt(0) <= '9');
    }

    private static int value(String text, Map<String, Integer> values) {
        return isNumber(text) ? Integer.parseInt(text) : values.get(text);
    }

    /**
     * Run the program on one input. Each line is [result, left, op, right] or, for a choice,
     * [result, condition, "?", if true, if false]. The value of the last line is returned.
     */
    public static int evaluate(String[][] program, List<String> names, int[] args) {
        Map<String, Integer> values = new HashMap<>();
        for (int i = 0; i < names.size(); i++) {
            values.put(names.get(i), args[i]);
        }
        int last = 0;
        for (String[] line : program) {
            int left = value(line[LEFT], values);
            String op = line[OP];
            if (op.equals("?")) {
                last = left != 0 ? value(line[RIGHT], values) : value(line[ELSE], values);
            } else {
                int right = value(line[RIGHT], values);
                last = switch (op) {
                    case "+" -> left + right;
                    case "-" -> left - right;
                    case "*" -> left * right;
                    case "<" -> left < right ? 1 : 0;
                    case "<=" -> left <= right ? 1 : 0;
                    case ">" -> left > right ? 1 : 0;
                    case ">=" -> left >= right ? 1 : 0;
                    case "==" -> left == right ? 1 : 0;
                    default -> left != right ? 1 : 0;
                };
            }
            values.put(line[RESULT], last);
        }
        return last;
    }

    /**
     * Every single change to try, as (line, column, new text): each operator replaced by its near
     * relatives, and each constant moved up and down by one.
     */
    public static List<Change> mutations(String[][] program) {
        List<Change> changes = new ArrayList<>();
        for (int at = 0; at < program.length; at++) {
            String[] line = program[at];
            for (String other : swaps(line[OP])) {
                changes.add(new Change(at, OP, other));
            }
            for (int column = LEFT; column < line.length; column++) {
                if (column != OP && isNumber(line[column])) {
                    changes.add(new Change(at, column, String.valueOf(Integer.parseInt(line[column]) + 1)));
                    changes.add(new Change(at, column, String.valueOf(Integer.parseInt(line[column]) - 1)));
                }
            }
        }
        return changes;
    }

    /** The number of the first test the program fails, or -1 if it passes them all. */
    public static int firstFailure(String[][] program, List<String> names, List<Test> tests) {
        for (int k = 0; k < tests.size(); k++) {
            if (evaluate(program, names, tests.get(k).args()) != tests.get(k).expect()) {
                return k;
            }
        }
        return -1;
    }

    /** Run the suite on every mutant. Return how many were killed and how many there were. */
    public static Score mutationScore(String[][] program, List<String> names, List<Test> tests, TracedGrid code,
            TracedGrid results, Tracer t) {
        int killed = 0;
        List<Change> changes = mutations(program);
        for (int number = 0; number < changes.size(); number++) {
            int at = changes.get(number).line();
            int column = changes.get(number).column();
            String text = changes.get(number).text();
            String original = program[at][column];
            program[at][column] = text; // make the mutant
            code.setText(at, column, text);
            code.mark(at, column, "pivot");
            int row = results.addRow((number + 1) + ": line " + (at + 1) + ", " + original + " to " + text);
            int failed = firstFailure(program, names, tests);
            int last = failed < 0 ? tests.size() - 1 : failed;
            for (int k = 0; k <= last; k++) { // a run stops at the first failing test
                results.setText(row, k, k == failed ? "fail" : "pass");
            }
            if (failed >= 0) {
                killed++;
                results.setText(row, tests.size(), "dead");
                results.mark(row, tests.size(), "done");
            } else {
                results.setText(row, tests.size(), "live");
                results.mark(row, tests.size(), "rejected");
            }
            program[at][column] = original; // and put the code back
            code.setText(at, column, original);
            code.mark(at, column, "idle");
            t.set("killed", killed + " of " + (number + 1));
        }
        return new Score(killed, changes.size());
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Killed");
        t.legend("rejected", "Survived");
        t.legend("pivot", "Mutated");
        List<Json> lines = input.get("program").asList();
        String[][] program = new String[lines.size()][];
        List<String> rows = new ArrayList<>();
        for (int at = 0; at < lines.size(); at++) {
            List<Json> cells = lines.get(at).asList();
            program[at] = new String[cells.size()];
            for (int column = 0; column < cells.size(); column++) {
                program[at][column] = cells.get(column).asString();
            }
            rows.add(String.valueOf(at + 1));
        }
        List<String> names = new ArrayList<>();
        for (Json name : input.get("inputs").asList()) {
            names.add(name.asString());
        }
        List<Test> tests = new ArrayList<>();
        List<String> labels = new ArrayList<>();
        for (Json test : input.get("tests").asList()) {
            int[] args = test.get("args").asIntArray();
            int expect = test.get("expect").asInt();
            tests.add(new Test(args, expect));
            StringBuilder label = new StringBuilder("f(");
            for (int i = 0; i < args.length; i++) {
                if (i > 0) {
                    label.append(", ");
                }
                label.append(args[i]);
            }
            labels.add(label + ") = " + expect);
        }
        TracedGrid code = t.table("program", rows, List.of("result", "left", "op", "right", "else"));
        for (int at = 0; at < program.length; at++) {
            for (int column = 0; column < program[at].length; column++) {
                code.setText(at, column, program[at][column]);
            }
        }
        List<String> columns = new ArrayList<>(labels);
        columns.add("verdict");
        TracedGrid results = t.table("mutants", List.of(), columns);
        int failed = firstFailure(program, names, tests);
        if (failed >= 0) {
            t.note("The unchanged program fails test " + (failed + 1) + " (" + labels.get(failed)
                    + "): the suite must pass before mutants mean anything");
            return;
        }
        t.note("The unchanged program passes all " + tests.size()
                + " tests. Now change it, one small thing at a time");
        Score score = mutationScore(program, names, tests, code, results, t);
        int killed = score.killed();
        int total = score.total();
        if (total == 0) {
            t.note("There is nothing to mutate in this program");
        } else if (killed == total) {
            t.note("All " + total + " mutants are killed: every small change to the code makes some test fail");
        } else {
            int alive = total - killed;
            t.note("Mutation score " + killed + " of " + total + ": " + alive + " "
                    + (alive == 1 ? "mutant survives" : "mutants survive") + ", so the tests would not notice "
                    + (alive == 1 ? "that change" : "those changes") + " to the code");
        }
    }
}

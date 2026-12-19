// Program synthesis by example: find an expression that maps every example input to its wanted output
// by enumerating expressions from the smallest up. Each new expression is built from two already kept
// and is judged by its outputs on the examples; one that behaves like an expression already kept is
// dropped, so that only one representative of each behaviour is ever built upon.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class ProgramSynthesis {
    /** An input, a constant, or an operator applied to two smaller expressions of the bank. */
    static final class Expression {
        String text = "";
        int size = 1; // the number of inputs, constants and operators in it
        int[] values = new int[0]; // its output on each example: its behaviour
        String op = "";
        int left = -1; // positions in the bank
        int right = -1;
        int argument = -1; // which input it is, if it is one
        int constant;
        int row = -1; // its row in the table, if it is shown
    }

    record Example(int[] args, int want) {}

    private final Tracer t;
    private final List<String> names = new ArrayList<>();
    private final int[] constants;
    private final List<String> operators = new ArrayList<>();
    final List<Example> examples;
    private final int[] wanted;
    private final boolean prune;
    private final int detailSize;
    private final int maxCandidates;
    private boolean capped;
    final List<Expression> bank = new ArrayList<>();
    private final List<List<Integer>> sized = new ArrayList<>(); // sized[s] lists the bank positions of the expressions of size s
    private int tried;
    final TracedGrid table;
    private final TracedGrid sizes;

    ProgramSynthesis(Json input, Tracer t) {
        this.t = t;
        for (Json name : input.get("inputs").asList()) {
            names.add(name.asString());
        }
        constants = input.get("constants").asIntArray();
        for (Json op : input.get("operators").asList()) {
            operators.add(op.asString());
        }
        examples = examplesOf(input.get("examples"));
        wanted = new int[examples.size()];
        List<String> labels = new ArrayList<>();
        for (int k = 0; k < wanted.length; k++) {
            wanted[k] = examples.get(k).want();
            labels.add(label(examples.get(k).args()));
        }
        prune = input.get("prune").asBoolean();
        detailSize = input.get("detail_size").asInt();
        maxCandidates = input.get("max_candidates").asInt();
        table = t.table("bank", List.of(), labels);
        sizes = t.table("sizes", List.of(), List.of("tried", "kept"));
        int row = table.addRow("wanted");
        for (int k = 0; k < wanted.length; k++) {
            table.set(row, k, wanted[k]);
            table.mark(row, k, "target");
        }
    }

    static List<Example> examplesOf(Json list) {
        List<Example> examples = new ArrayList<>();
        for (Json item : list.asList()) {
            examples.add(new Example(item.get("args").asIntArray(), item.get("want").asInt()));
        }
        return examples;
    }

    private static int apply(String op, int a, int b) {
        switch (op) {
            case "+":
                return a + b;
            case "-":
                return a - b;
            case "*":
                return a * b;
            case "max":
                return a > b ? a : b;
            default:
                throw new IllegalArgumentException("unknown operator: " + op);
        }
    }

    String label(int[] args) {
        StringBuilder text = new StringBuilder();
        for (int k = 0; k < names.size(); k++) {
            text.append(k > 0 ? ", " : "").append(names.get(k)).append('=').append(args[k]);
        }
        return text.toString();
    }

    private static String bracketed(Expression e) {
        return e.size == 1 || e.op.equals("max") ? e.text : "(" + e.text + ")";
    }

    private Expression combine(String op, int left, int right) {
        Expression a = bank.get(left);
        Expression b = bank.get(right);
        Expression e = new Expression();
        e.values = new int[examples.size()];
        for (int k = 0; k < e.values.length; k++) {
            e.values[k] = apply(op, a.values[k], b.values[k]);
        }
        e.text = op.equals("max") ? "max(" + a.text + ", " + b.text + ")" : bracketed(a) + " " + op + " " + bracketed(b);
        e.size = a.size + b.size + 1;
        e.op = op;
        e.left = left;
        e.right = right;
        return e;
    }

    /** The position of a kept expression with exactly these outputs, or -1. */
    private int twin(int[] values) {
        for (int position = 0; position < bank.size(); position++) {
            if (Arrays.equals(bank.get(position).values, values)) {
                return position;
            }
        }
        return -1;
    }

    /** Give an expression a row in the table: its output on each example. */
    void show(Expression e) {
        e.row = table.addRow(e.text);
        for (int k = 0; k < e.values.length; k++) {
            table.set(e.row, k, e.values[k]);
            if (e.values[k] == wanted[k]) {
                table.mark(e.row, k, "done");
            }
        }
    }

    /**
     * Judge one candidate by its behaviour: drop it if a kept expression already behaves the same,
     * otherwise keep it. Returns whether it is the program wanted.
     */
    private boolean consider(Expression e, boolean detailed) {
        tried++;
        int same = prune ? twin(e.values) : -1;
        if (same != -1) {
            if (detailed) {
                t.set("candidate", e.text + " behaves like " + bank.get(same).text + ": dropped");
                if (bank.get(same).row != -1) {
                    table.get(bank.get(same).row, 0);
                }
            }
            return false;
        }
        bank.add(e);
        sized.get(e.size).add(bank.size() - 1);
        if (detailed) {
            t.set("candidate", e.text + ": kept");
            show(e);
        }
        return Arrays.equals(e.values, wanted);
    }

    /**
     * Build and judge every candidate of one size, in a fixed order, stopping at the program wanted
     * (returns true) or at the limit on candidates (sets capped).
     */
    private boolean grow(int size, boolean detailed) {
        if (size == 1) {
            for (int k = 0; k < names.size(); k++) {
                Expression e = new Expression();
                e.text = names.get(k);
                e.values = new int[examples.size()];
                for (int i = 0; i < e.values.length; i++) {
                    e.values[i] = examples.get(i).args()[k];
                }
                e.argument = k;
                if (consider(e, detailed)) {
                    return true;
                }
            }
            for (int constant : constants) {
                Expression e = new Expression();
                e.text = String.valueOf(constant);
                e.values = new int[examples.size()];
                Arrays.fill(e.values, constant);
                e.constant = constant;
                if (consider(e, detailed)) {
                    return true;
                }
            }
            return false;
        }
        for (int leftSize = 1; leftSize < size - 1; leftSize += 2) { // the sizes of the two parts add up to one less
            for (int left : sized.get(leftSize)) {
                for (int right : sized.get(size - 1 - leftSize)) {
                    for (String op : operators) {
                        if (tried == maxCandidates) {
                            capped = true;
                            return false;
                        }
                        if (consider(combine(op, left, right), detailed)) {
                            return true;
                        }
                    }
                }
            }
        }
        return false;
    }

    /**
     * Grow expressions by size until one produces every wanted output. Returns its position in the
     * bank, or -1 if the size limit or the limit on candidates is reached first.
     */
    int search(int maxSize) {
        for (int size = 0; size <= maxSize; size++) {
            sized.add(new ArrayList<>());
        }
        for (int size = 1; size <= maxSize; size += 2) { // a binary operator joins two odd sizes into an odd size
            int row = sizes.addRow("size " + size);
            int triedBefore = tried;
            int keptBefore = bank.size();
            boolean found = grow(size, size <= detailSize);
            sizes.set(row, 0, tried - triedBefore);
            sizes.set(row, 1, bank.size() - keptBefore);
            t.set("tried", tried);
            t.set("kept", bank.size());
            if (found) {
                return bank.size() - 1;
            }
            if (capped) {
                t.note("Stopped at the limit of " + tried + " candidates, part of the way through size " + size);
                return -1;
            }
            if (size == detailSize && size < maxSize) {
                t.note("Larger sizes are built the same way: from here on only their counts are shown");
            }
        }
        t.note("No expression of size " + maxSize + " or less fits the examples");
        return -1;
    }

    /** Run a kept expression on inputs it was not built from. */
    int value(int position, int[] args) {
        Expression e = bank.get(position);
        if (e.argument != -1) {
            return args[e.argument];
        }
        if (e.op.isEmpty()) {
            return e.constant;
        }
        return apply(e.op, value(e.left, args), value(e.right, args));
    }

    /** Search for a program, then run it on the held-out examples. Returns the bank position found, or -1. */
    public static int synthesise(Json input, Tracer t) {
        t.legend("target", "Wanted");
        t.legend("done", "Matches");
        t.legend("path", "Found");
        t.legend("frontier", "Wrong");
        ProgramSynthesis search = new ProgramSynthesis(input, t);
        List<Example> heldOut = examplesOf(input.get("held_out"));
        List<String> labels = new ArrayList<>();
        for (Example example : search.examples) {
            labels.add(search.label(example.args()));
        }
        for (Example example : heldOut) {
            labels.add("held out: " + search.label(example.args()));
        }
        TracedGrid check = t.table("examples", labels, List.of("want", "got"));
        List<Example> all = new ArrayList<>(search.examples);
        all.addAll(heldOut);
        for (int k = 0; k < all.size(); k++) {
            check.set(k, 0, all.get(k).want());
        }
        int found = search.search(input.get("max_size").asInt());
        t.set("candidate", null);
        if (found == -1) {
            return found;
        }
        Expression program = search.bank.get(found);
        if (program.row == -1) {
            search.show(program);
        }
        for (int k = 0; k < search.examples.size(); k++) {
            search.table.mark(program.row, k, "path");
        }
        t.note(program.text + " gives the wanted output on every example, and nothing smaller does");
        int wrong = 0;
        for (int k = 0; k < all.size(); k++) {
            int got = search.value(found, all.get(k).args());
            check.set(k, 1, got);
            check.mark(k, 1, got == all.get(k).want() ? "done" : "frontier");
            if (got != all.get(k).want()) {
                wrong++;
            }
        }
        if (wrong > 0) {
            t.note("But it is wrong on " + wrong + " of the " + heldOut.size() + " held-out examples: "
                    + "it fits what it was shown, and that was not enough to pin the intended program down");
        } else if (!heldOut.isEmpty()) {
            t.note("It is right on the " + heldOut.size() + " held-out examples as well");
        }
        return found;
    }

    public static void run(Json input, Tracer t) {
        synthesise(input, t);
    }
}

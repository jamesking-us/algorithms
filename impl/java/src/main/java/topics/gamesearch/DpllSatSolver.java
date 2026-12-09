// DPLL: decide whether a formula in conjunctive normal form can be made true, by guessing and propagating.
package topics.gamesearch;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedStack;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/**
 * A formula over variables x1..xn: every clause must have at least one true literal.
 *
 * <p>A literal is a variable number, negative for "not". The table has a row for every clause and
 * a column for every variable, holding +1 or -1 where the variable occurs.
 */
public final class DpllSatSolver {
    private final int variables;
    private final int[][] clauses;
    private final Tracer t;
    private final List<List<Integer>> occurs = new ArrayList<>(); // the clauses each variable is in
    private final TracedGrid table;
    private final TracedGrid assignment;
    private final TracedStack trail;
    final int[] value; // +1 true, -1 false, 0 not yet decided
    int decisions;
    int conflicts;

    DpllSatSolver(int variables, int[][] clauses, Tracer t) {
        this.variables = variables;
        this.clauses = clauses;
        this.t = t;
        List<String> names = new ArrayList<>();
        for (int v = 1; v <= variables; v++) {
            names.add("x" + v);
        }
        for (int v = 0; v <= variables; v++) {
            occurs.add(new ArrayList<>());
        }
        StringBuilder rows = new StringBuilder();
        StringBuilder labels = new StringBuilder();
        for (int c = 0; c < clauses.length; c++) {
            String[] signs = new String[variables];
            Arrays.fill(signs, "null");
            for (int literal : clauses[c]) {
                signs[Math.abs(literal) - 1] = literal > 0 ? "1" : "-1";
                occurs.get(Math.abs(literal)).add(c);
            }
            rows.append(c > 0 ? ", " : "").append('[').append(String.join(", ", signs)).append(']');
            labels.append(c > 0 ? ", " : "").append('"').append(clauseText(clauses[c])).append('"');
        }
        StringBuilder columns = new StringBuilder();
        for (int v = 0; v < variables; v++) {
            columns.append(v > 0 ? ", " : "").append('"').append(names.get(v)).append('"');
        }
        table = t.grid("clauses", Json.parse("{\"values\": [" + rows + "], \"row_labels\": [" + labels
                + "], \"col_labels\": [" + columns + "]}"));
        assignment = t.table("assignment", List.of("value"), names);
        trail = t.stack("trail");
        value = new int[variables + 1];
    }

    private static String literalText(int literal) {
        return literal > 0 ? "x" + literal : "¬x" + -literal;
    }

    private static String clauseText(int[] clause) {
        List<String> parts = new ArrayList<>();
        for (int literal : clause) {
            parts.add(literalText(literal));
        }
        return String.join(" ∨ ", parts);
    }

    /** +1 if the literal is true, -1 if it is false, 0 if its variable is undecided. */
    private int literalValue(int literal) {
        int v = value[Math.abs(literal)];
        return literal > 0 ? v : -v;
    }

    /** Make a literal true: a guess, or forced by the clauses. */
    private void assign(int literal, boolean decision) {
        int v = Math.abs(literal);
        value[v] = literal > 0 ? 1 : -1;
        trail.push(literal);
        assignment.set(0, v - 1, literal > 0 ? 1 : 0);
        assignment.mark(0, v - 1, decision ? "pivot" : "path");
        for (int c : occurs.get(v)) {
            table.mark(c, v - 1, literalValue(signIn(c, v)) > 0 ? "done" : "rejected");
        }
    }

    /** The literal of variable v in clause c. */
    private int signIn(int c, int v) {
        for (int literal : clauses[c]) {
            if (Math.abs(literal) == v) {
                return literal;
            }
        }
        return 0;
    }

    /** Take back every assignment made since the trail was `depth` long. */
    private void undo(int depth) {
        while (trail.size() > depth) {
            int v = Math.abs(trail.pop());
            value[v] = 0;
            assignment.clear(0, v - 1);
            assignment.mark(0, v - 1, "idle");
            for (int c : occurs.get(v)) {
                table.mark(c, v - 1, "idle");
            }
        }
    }

    private boolean satisfied(int c) {
        for (int literal : clauses[c]) {
            if (literalValue(literal) > 0) {
                return true;
            }
        }
        return false;
    }

    /** The literals of a clause whose variables are undecided. */
    private List<Integer> openLiterals(int c) {
        List<Integer> left = new ArrayList<>();
        for (int literal : clauses[c]) {
            if (literalValue(literal) == 0) {
                left.add(literal);
            }
        }
        return left;
    }

    /** Make every forced assignment. Returns false if some clause can no longer be satisfied. */
    private boolean propagate() {
        while (true) {
            boolean forced = false;
            for (int c = 0; c < clauses.length; c++) {
                if (satisfied(c)) {
                    continue;
                }
                List<Integer> left = openLiterals(c);
                if (left.isEmpty()) {
                    conflicts++;
                    t.set("conflicts", conflicts);
                    t.note("Every literal of " + clauseText(clauses[c]) + " is false: a conflict");
                    return false;
                }
                if (left.size() == 1) {
                    // A unit clause: its last literal must be true.
                    int literal = left.get(0);
                    table.mark(c, Math.abs(literal) - 1, "active");
                    t.note("Only " + literalText(literal) + " is left in " + clauseText(clauses[c]) + ": it must be true");
                    assign(literal, false);
                    forced = true;
                    break;
                }
            }
            if (forced) {
                continue;
            }
            // A pure literal: a variable that occurs with only one sign in the clauses still open.
            for (int v = 1; v <= variables; v++) {
                if (value[v] != 0) {
                    continue;
                }
                int signs = 0; // bit 1: occurs positive, bit 2: occurs negative
                for (int c : occurs.get(v)) {
                    if (!satisfied(c)) {
                        signs |= signIn(c, v) > 0 ? 1 : 2;
                    }
                }
                if (signs == 1 || signs == 2) {
                    int literal = signs == 1 ? v : -v;
                    t.note("x" + v + " occurs only as " + literalText(literal) + " in the open clauses: make it true");
                    assign(literal, false);
                    forced = true;
                    break;
                }
            }
            if (!forced) {
                return true;
            }
        }
    }

    /** Propagate, then guess a variable both ways in turn, backtracking from conflicts. */
    boolean solve() {
        if (!propagate()) {
            return false;
        }
        int undecided = 0;
        for (int c = 0; c < clauses.length; c++) {
            if (!satisfied(c)) {
                undecided = Math.abs(openLiterals(c).get(0)); // a variable of the first open clause
                break;
            }
        }
        if (undecided == 0) {
            return true; // every clause is satisfied
        }
        for (int literal : new int[] {undecided, -undecided}) {
            int depth = trail.size();
            decisions++;
            t.set("decisions", decisions);
            t.note("Guess x" + undecided + " = " + (literal > 0 ? "true" : "false"));
            assign(literal, true);
            if (solve()) {
                return true;
            }
            undo(depth);
        }
        return false;
    }

    private static String tally(int decisions, int conflicts) {
        String guesses = decisions == 1 ? "1 guess" : decisions + " guesses";
        String clashes = conflicts == 1 ? "1 conflict" : conflicts + " conflicts";
        return guesses + ", " + clashes;
    }

    /** A satisfying assignment (+1 true, -1 false, 0 either, for x1..xn), or null if there is none. */
    public static int[] satisfiable(int variables, int[][] clauses, Tracer t) {
        t.legend("pivot", "Guess");
        t.legend("path", "Forced");
        t.legend("done", "True");
        t.legend("rejected", "False");
        DpllSatSolver dpll = new DpllSatSolver(variables, clauses, t);
        if (!dpll.solve()) {
            t.note("Unsatisfiable: every guess ends in a conflict (" + tally(dpll.decisions, dpll.conflicts) + ")");
            return null;
        }
        t.note("Satisfiable: every clause has a true literal (" + tally(dpll.decisions, dpll.conflicts) + ")");
        return Arrays.copyOfRange(dpll.value, 1, dpll.value.length);
    }

    public static void run(Json input, Tracer t) {
        List<Json> list = input.get("clauses").asList();
        int[][] clauses = new int[list.size()][];
        for (int c = 0; c < clauses.length; c++) {
            clauses[c] = list.get(c).asIntArray();
        }
        satisfiable(input.get("variables").asInt(), clauses, t);
    }
}

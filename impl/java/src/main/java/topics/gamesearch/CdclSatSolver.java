// Conflict-driven clause learning (CDCL): a SAT solver that guesses and propagates like DPLL, but after
// each conflict works out which earlier assignments caused it, records that as a new clause, and jumps
// straight back to the level where the new clause forces a value. With learning switched off it is plain
// chronological backtracking, for comparison.
package topics.gamesearch;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedSymbolStack;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/**
 * A formula over variables x1..xn: every clause must have at least one true literal.
 *
 * <p>A literal is a variable number, negative for "not". The trail lists the literals made true, in
 * order; each has a decision level (how many guesses were in force when it was made) and, unless it
 * was a guess, a reason: the clause that forced it.
 */
public final class CdclSatSolver {
    private final Tracer t;
    private final List<List<Integer>> clauses = new ArrayList<>();
    private final List<String> names = new ArrayList<>(); // c1, c2, ... for the formula and L1, L2, ... for learned clauses
    private final TracedGrid table;
    private final TracedSymbolStack shown;
    final int[] value; // +1 true, -1 false, 0 not yet decided
    private final int[] levelOf;
    private final int[] reason; // the clause that forced the variable, -1 for a guess
    private final List<Integer> trail = new ArrayList<>();
    private final List<Integer> levelStart = new ArrayList<>(); // the length of the trail when each guess was made
    private final List<Boolean> flipped = new ArrayList<>(); // without learning: a level's guess has been tried both ways
    private int learned;
    int decisions;
    int conflicts;

    CdclSatSolver(int variables, int[][] clauses, Tracer t) {
        this.t = t;
        List<String> columns = new ArrayList<>();
        for (int v = 1; v <= variables; v++) {
            columns.add("x" + v);
        }
        table = t.table("clauses", List.of(), columns);
        shown = t.symbolStack("trail");
        value = new int[variables + 1];
        levelOf = new int[variables + 1];
        reason = new int[variables + 1];
        Arrays.fill(reason, -1);
        for (int[] clause : clauses) {
            List<Integer> literals = new ArrayList<>();
            for (int literal : clause) {
                literals.add(literal);
            }
            addClause(literals, "c" + (this.clauses.size() + 1));
        }
    }

    private static String literalText(int literal) {
        return literal > 0 ? "x" + literal : "¬x" + -literal;
    }

    private static String clauseText(List<Integer> clause) {
        if (clause.isEmpty()) {
            return "the empty clause";
        }
        StringBuilder text = new StringBuilder();
        for (int i = 0; i < clause.size(); i++) {
            text.append(i > 0 ? " ∨ " : "").append(literalText(clause.get(i)));
        }
        return text.toString();
    }

    /**
     * The resolvent of two clauses on a variable that one has plainly and the other negated:
     * every other literal of both, each once, the first clause's literals first.
     */
    private static List<Integer> resolve(List<Integer> clause, List<Integer> reason, int variable) {
        List<Integer> result = new ArrayList<>();
        for (int literal : clause) {
            if (Math.abs(literal) != variable) {
                result.add(literal);
            }
        }
        for (int literal : reason) {
            if (Math.abs(literal) != variable && !result.contains(literal)) {
                result.add(literal);
            }
        }
        return result;
    }

    /** Append a clause to the formula and to the table: +1 or -1 where a variable occurs. */
    private int addClause(List<Integer> clause, String name) {
        int row = table.addRow(name + ": " + clauseText(clause));
        for (int literal : clause) {
            table.set(row, Math.abs(literal) - 1, literal > 0 ? 1 : -1);
        }
        clauses.add(clause);
        names.add(name);
        return row;
    }

    private int level() {
        return levelStart.size();
    }

    private int levelOf(int literal) {
        return levelOf[Math.abs(literal)];
    }

    /** +1 if the literal is true, -1 if it is false, 0 if its variable is undecided. */
    private int literalValue(int literal) {
        int v = value[Math.abs(literal)];
        return literal > 0 ? v : -v;
    }

    /** Make a literal true at the current level: a guess (reason -1), or forced by a clause. */
    private void assign(int literal, int because) {
        int v = Math.abs(literal);
        value[v] = literal > 0 ? 1 : -1;
        levelOf[v] = level();
        reason[v] = because;
        trail.add(literal);
        String why = because == -1 ? "guess" : names.get(because);
        shown.push(literalText(literal) + " @" + level() + " " + why);
        for (int c = 0; c < clauses.size(); c++) {
            if (clauses.get(c).contains(literal)) {
                table.mark(c, v - 1, "done");
            } else if (clauses.get(c).contains(-literal)) {
                table.mark(c, v - 1, "visited");
            }
        }
    }

    /** Take back every assignment made since the trail was `length` long. */
    private void undoTo(int length) {
        while (trail.size() > length) {
            int literal = trail.remove(trail.size() - 1);
            int v = Math.abs(literal);
            shown.pop();
            value[v] = 0;
            for (int c = 0; c < clauses.size(); c++) {
                if (clauses.get(c).contains(literal) || clauses.get(c).contains(-literal)) {
                    table.mark(c, v - 1, "idle");
                }
            }
        }
    }

    /** Drop every decision level above `target`. */
    private void jumpBack(int target) {
        if (target < level()) {
            undoTo(levelStart.get(target));
            levelStart.subList(target, levelStart.size()).clear();
            flipped.subList(target, flipped.size()).clear();
        }
        t.set("level", level());
    }

    private boolean satisfied(int c) {
        for (int literal : clauses.get(c)) {
            if (literalValue(literal) > 0) {
                return true;
            }
        }
        return false;
    }

    /** Make every forced assignment. Returns the number of a clause with every literal false, or -1. */
    private int propagate() {
        boolean changed = true;
        while (changed) {
            changed = false;
            for (int c = 0; c < clauses.size(); c++) {
                if (satisfied(c)) {
                    continue;
                }
                List<Integer> left = new ArrayList<>();
                for (int literal : clauses.get(c)) {
                    if (literalValue(literal) == 0) {
                        left.add(literal);
                    }
                }
                if (left.isEmpty()) {
                    return c;
                }
                if (left.size() == 1) {
                    // A unit clause: its last literal must be true, and the clause is the reason.
                    assign(left.get(0), c);
                    changed = true;
                }
            }
        }
        return -1;
    }

    /** Guess true for the lowest-numbered undecided variable. False if every clause is already satisfied. */
    private boolean decide() {
        boolean open = false;
        for (int c = 0; c < clauses.size(); c++) {
            if (!satisfied(c)) {
                open = true;
            }
        }
        if (!open) {
            return false;
        }
        int v = 1;
        while (value[v] != 0) {
            v++;
        }
        levelStart.add(trail.size());
        flipped.add(false);
        decisions++;
        t.set("decisions", decisions);
        t.set("level", level());
        assign(v, -1);
        return true;
    }

    private int atCurrentLevel(List<Integer> clause) {
        int count = 0;
        for (int literal : clause) {
            if (levelOf(literal) == level()) {
                count++;
            }
        }
        return count;
    }

    /**
     * Work back from a conflict to a clause that the formula implies and that rules it out.
     *
     * <p>Start from the clause with every literal false. While it has more than one literal from the
     * current level, resolve it with the reason of the one assigned last. What is left has a single
     * literal from the current level: the first unique implication point. At level 0 nothing was
     * guessed, so the resolving goes on until no literal is left at all.
     */
    private List<Integer> analyse(int conflict) {
        List<Integer> clause = new ArrayList<>(clauses.get(conflict));
        t.set("resolvent", clauseText(clause));
        int position = trail.size() - 1;
        int keep = level() > 0 ? 1 : 0;
        while (atCurrentLevel(clause) > keep) {
            while (!clause.contains(-trail.get(position))) {
                position--;
            }
            int v = Math.abs(trail.get(position));
            int because = reason[v];
            table.mark(because, v - 1, "active");
            clause = resolve(clause, clauses.get(because), v);
            t.note(literalText(trail.get(position)) + " was forced by " + names.get(because) + ": resolving on x" + v
                    + " leaves " + clauseText(clause));
            t.set("resolvent", clauseText(clause));
            table.mark(because, v - 1, "done");
        }
        return clause;
    }

    /**
     * Add a learned clause, jump back to the deepest level of its other literals, and make its
     * one literal from the conflict level true: the clause now forces it.
     */
    private void learn(List<Integer> clause) {
        int asserting = 0;
        int back = 0;
        for (int literal : clause) {
            if (levelOf(literal) == level()) {
                asserting = literal;
            } else if (levelOf(literal) > back) {
                back = levelOf(literal);
            }
        }
        learned++;
        t.note("Learn L" + learned + ": " + clauseText(clause) + ". Jump back to level " + back + ", where it forces "
                + literalText(asserting));
        jumpBack(back);
        int row = addClause(clause, "L" + learned);
        for (int literal : clause) {
            if (literal != asserting) {
                table.mark(row, Math.abs(literal) - 1, "visited");
            }
        }
        t.set("resolvent", null);
        assign(asserting, row);
    }

    /**
     * Without learning: return to the most recent guess not yet tried both ways and flip it.
     * False if there is none left.
     */
    private boolean backtrack() {
        while (level() > 0 && flipped.get(flipped.size() - 1)) {
            jumpBack(level() - 1);
        }
        if (level() == 0) {
            return false;
        }
        int start = levelStart.get(levelStart.size() - 1);
        int guess = trail.get(start);
        t.note("Take back the latest guess not yet tried both ways, x" + Math.abs(guess) + ", and try it false");
        undoTo(start);
        flipped.set(flipped.size() - 1, true);
        t.set("level", level());
        assign(-guess, -1);
        return true;
    }

    /** Propagate, guess, and on every conflict either learn a clause and jump back, or backtrack. */
    boolean solve(boolean learning) {
        t.set("level", 0);
        while (true) {
            int conflict = propagate();
            if (conflict == -1) {
                if (!decide()) {
                    return true;
                }
                continue;
            }
            conflicts++;
            t.set("conflicts", conflicts);
            for (int literal : clauses.get(conflict)) {
                table.mark(conflict, Math.abs(literal) - 1, "target");
            }
            t.note("Conflict: every literal of " + names.get(conflict) + " is false");
            List<Integer> clause = new ArrayList<>();
            if (learning) {
                clause = analyse(conflict);
            }
            for (int literal : clauses.get(conflict)) {
                table.mark(conflict, Math.abs(literal) - 1, "visited");
            }
            if (!learning) {
                if (!backtrack()) {
                    return false;
                }
            } else if (clause.isEmpty()) {
                return false;
            } else {
                learn(clause);
            }
        }
    }

    private String tally() {
        String guesses = decisions == 1 ? "1 guess" : decisions + " guesses";
        String clashes = conflicts == 1 ? "1 conflict" : conflicts + " conflicts";
        return guesses + ", " + clashes;
    }

    /** A satisfying assignment (+1 true, -1 false, 0 either, for x1..xn), or null if there is none. */
    public static int[] satisfiable(int variables, int[][] clauses, boolean learning, Tracer t) {
        t.legend("done", "True");
        t.legend("visited", "False");
        t.legend("target", "Conflict");
        t.legend("active", "Resolved on");
        CdclSatSolver solver = new CdclSatSolver(variables, clauses, t);
        if (solver.solve(learning)) {
            t.note("Satisfiable: every clause has a true literal (" + solver.tally() + ")");
            return Arrays.copyOfRange(solver.value, 1, solver.value.length);
        }
        if (learning) {
            t.note("Resolving reached the empty clause, which nothing satisfies: unsatisfiable (" + solver.tally() + ")");
        } else {
            t.note("Unsatisfiable: every guess has failed both ways (" + solver.tally() + ")");
        }
        return null;
    }

    public static void run(Json input, Tracer t) {
        List<Json> list = input.get("clauses").asList();
        int[][] clauses = new int[list.size()][];
        for (int c = 0; c < clauses.length; c++) {
            clauses[c] = list.get(c).asIntArray();
        }
        satisfiable(input.get("variables").asInt(), clauses, input.get("learning").asBoolean(), t);
    }
}

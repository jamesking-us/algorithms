// Prolog-style resolution (SLD): answer a query against facts and rules by taking the first goal, trying
// each clause whose head unifies with it in the order written, replacing the goal by that clause's body,
// and going back to the most recent untried clause whenever a goal cannot be resolved.
package topics.gamesearch;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedSymbolStack;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

/**
 * A program, a substitution built up by unification, and the trail that lets it be undone.
 *
 * <p>An atom is a predicate name followed by its arguments, each a constant or a variable.
 */
public final class SldResolution {
    private final String[][][] program;
    private final int depthLimit;
    private final int stepLimit;
    private final Tracer t;
    private final Map<String, String> binding = new HashMap<>(); // what each bound variable stands for
    private final List<String> bound = new ArrayList<>(); // the variables bound so far, in order, so binding can be undone
    private final List<String> variables = new ArrayList<>();
    private final int[] uses;
    private final TracedGrid clauses;
    private final TracedSymbolStack pending; // the goals still to prove, the next one on top
    private final TracedSymbolStack trail;
    private final TracedGrid found;
    int steps; // clause heads tried against a goal
    String stopped = ""; // why the search was cut short, if it was
    final List<String[]> answers = new ArrayList<>();

    SldResolution(String[][][] program, String[][] query, int depthLimit, int stepLimit, Tracer t) {
        this.program = program;
        this.depthLimit = depthLimit;
        this.stepLimit = stepLimit;
        this.t = t;
        for (String[] atom : query) {
            for (int k = 1; k < atom.length; k++) {
                if (isVariable(atom[k]) && !variables.contains(atom[k])) {
                    variables.add(atom[k]);
                }
            }
        }
        uses = new int[program.length];
        List<String> labels = new ArrayList<>();
        for (int k = 0; k < program.length; k++) {
            labels.add((k + 1) + ": " + clauseText(program[k]));
        }
        clauses = t.table("program", labels, List.of("used"));
        pending = t.symbolStack("goals");
        trail = t.symbolStack("bindings");
        found = t.table("answers", List.of(), variables.isEmpty() ? List.of("proved") : variables);
    }

    /** Variables start with a capital letter, as in Prolog; anything else is a constant. */
    private static boolean isVariable(String term) {
        return term.charAt(0) >= 'A' && term.charAt(0) <= 'Z';
    }

    private static String atomText(String[] atom) {
        StringBuilder text = new StringBuilder(atom[0]).append('(');
        for (int k = 1; k < atom.length; k++) {
            text.append(k > 1 ? ", " : "").append(atom[k]);
        }
        return text.append(')').toString();
    }

    private static String atomsText(String[][] atoms, int from) {
        StringBuilder text = new StringBuilder();
        for (int k = from; k < atoms.length; k++) {
            text.append(k > from ? ", " : "").append(atomText(atoms[k]));
        }
        return text.toString();
    }

    private static String clauseText(String[][] clause) {
        if (clause.length == 1) {
            return atomText(clause[0]) + ".";
        }
        return atomText(clause[0]) + " :- " + atomsText(clause, 1) + ".";
    }

    /** Follow the substitution from a variable to what it stands for now. */
    private String walk(String term) {
        while (binding.containsKey(term)) {
            term = binding.get(term);
        }
        return term;
    }

    /** An atom with the substitution applied to its arguments. */
    private String[] resolved(String[] atom) {
        String[] result = new String[atom.length];
        result[0] = atom[0];
        for (int k = 1; k < atom.length; k++) {
            result[k] = walk(atom[k]);
        }
        return result;
    }

    private void bind(String variable, String term) {
        binding.put(variable, term);
        bound.add(variable);
        trail.push(variable + " = " + term);
    }

    /** Forget every binding made since `length` variables were bound. */
    private void undo(int length) {
        while (bound.size() > length) {
            binding.remove(bound.remove(bound.size() - 1));
            trail.pop();
        }
    }

    /**
     * Make a goal and a clause head equal by binding variables, if that is possible.
     * Bindings made before a mismatch is found are left for the caller to undo.
     */
    private boolean unify(String[] goal, String[] head) {
        if (!goal[0].equals(head[0]) || goal.length != head.length) {
            return false;
        }
        for (int k = 1; k < goal.length; k++) {
            String a = walk(goal[k]);
            String b = walk(head[k]);
            if (a.equals(b)) {
                continue;
            }
            if (isVariable(b)) {
                bind(b, a);
            } else if (isVariable(a)) {
                bind(a, b);
            } else {
                return false; // two different constants
            }
        }
        return true;
    }

    /**
     * A copy of a clause with variables of its own: X becomes X1 at the first step of a derivation,
     * X2 at the second, and so on. No two steps of one derivation share a depth, so none share a name.
     */
    private static String[][] renamed(String[][] clause, int depth) {
        String[][] fresh = new String[clause.length][];
        for (int a = 0; a < clause.length; a++) {
            fresh[a] = new String[clause[a].length];
            fresh[a][0] = clause[a][0];
            for (int k = 1; k < clause[a].length; k++) {
                fresh[a][k] = isVariable(clause[a][k]) ? clause[a][k] + depth : clause[a][k];
            }
        }
        return fresh;
    }

    private void recordAnswer() {
        String[] values = new String[variables.size()];
        for (int k = 0; k < values.length; k++) {
            values[k] = walk(variables.get(k));
        }
        answers.add(values);
        int row = found.addRow("answer " + answers.size());
        if (variables.isEmpty()) {
            found.setText(row, 0, "yes");
            t.note("Nothing is left to prove: the query holds. Go back for other proofs");
            return;
        }
        StringBuilder shown = new StringBuilder();
        for (int k = 0; k < values.length; k++) {
            found.setText(row, k, values[k]);
            shown.append(k > 0 ? ", " : "").append(variables.get(k)).append(" = ").append(values[k]);
        }
        t.note("Nothing is left to prove: " + shown + ". Go back for more answers");
    }

    /**
     * Prove the goals in order, depth first, recording an answer each time none are left.
     * The stack on screen holds the same goals, the first of them on top.
     */
    private void solve(List<String[]> goals, int depth) {
        if (goals.isEmpty()) {
            recordAnswer();
            return;
        }
        String[] goal = resolved(goals.get(0));
        pending.pop();
        t.set("goal", atomText(goal));
        if (depth > depthLimit) {
            stopped = "Stopped " + depth + " goals deep: " + goal[0]
                    + " keeps calling itself with nothing new known. Prolog would go on until it ran out of memory";
            return;
        }
        for (int k = 0; k < program.length; k++) {
            String[][] clause = program[k];
            if (!clause[0][0].equals(goal[0]) || clause[0].length != goal.length) {
                continue; // another predicate: Prolog's index never looks at it
            }
            if (steps >= stepLimit) {
                stopped = "Stopped after " + steps + " resolution steps";
                return;
            }
            steps++;
            String[][] fresh = renamed(clause, depth);
            int mark = bound.size();
            clauses.get(k, 0);
            if (unify(goal, fresh[0])) {
                uses[k]++;
                clauses.set(k, 0, uses[k]);
                // The goal is replaced by the clause's body, with what is known so far filled in.
                List<String[]> body = new ArrayList<>();
                for (int at = 1; at < fresh.length; at++) {
                    body.add(resolved(fresh[at]));
                }
                for (int at = body.size() - 1; at >= 0; at--) {
                    pending.push(atomText(body.get(at)));
                }
                List<String[]> rest = new ArrayList<>(body);
                rest.addAll(goals.subList(1, goals.size()));
                solve(rest, depth + 1);
                if (!stopped.isEmpty()) {
                    return;
                }
                // Back here for another way to prove the goal: take the body off again.
                for (int at = 0; at < body.size(); at++) {
                    pending.pop();
                }
                t.set("goal", atomText(goal));
            }
            undo(mark);
        }
        // No clause is left for this goal: put it back and fail back to the choice made before it.
        t.note("No clause is left for " + atomText(goal) + ": go back to the choice before it");
        pending.push(atomText(goals.get(0)));
    }

    private static String[] terms(Json atom) {
        List<Json> list = atom.asList();
        String[] result = new String[list.size()];
        for (int k = 0; k < result.length; k++) {
            result[k] = list.get(k).asString();
        }
        return result;
    }

    private static String[][] atoms(Json list) {
        List<Json> items = list.asList();
        String[][] result = new String[items.size()][];
        for (int k = 0; k < result.length; k++) {
            result[k] = terms(items.get(k));
        }
        return result;
    }

    /** Run a query and return the finished search: its answers and whether it was cut short. */
    public static SldResolution answer(Json input, Tracer t) {
        String[][] query = atoms(input.get("query"));
        List<Json> rules = input.get("program").asList();
        String[][][] program = new String[rules.size()][][];
        for (int k = 0; k < program.length; k++) {
            program[k] = atoms(rules.get(k));
        }
        SldResolution search = new SldResolution(program, query, input.get("depth_limit").asInt(),
                input.get("step_limit").asInt(), t);
        t.note("Query: " + atomsText(query, 0) + "?");
        for (int at = query.length - 1; at >= 0; at--) {
            search.pending.push(atomText(query[at]));
        }
        search.solve(List.of(query), 1);
        if (search.stopped.isEmpty()) {
            t.set("goal", null);
        }
        t.set("steps", search.steps);
        if (!search.stopped.isEmpty()) {
            t.note(search.stopped);
        } else if (search.answers.isEmpty()) {
            t.note("Every clause has been tried and none led to a proof: the answer is no");
        } else {
            int count = search.answers.size();
            t.note("No clause is left to try: " + count + (count == 1 ? " answer" : " answers") + " in all");
        }
        return search;
    }

    public static void run(Json input, Tracer t) {
        answer(input, t);
    }
}

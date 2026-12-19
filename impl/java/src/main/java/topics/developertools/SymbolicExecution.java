// Symbolic execution: run a function on unknown inputs, fork at every branch that depends on them,
// carry the condition each path needs, drop paths whose condition nothing satisfies, and solve the
// condition of a path that reaches a failure to get an input that triggers it.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedSymbolStack;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class SymbolicExecution {
    private SymbolicExecution() {}

    private static String negated(String comparison) {
        return switch (comparison) {
            case "<" -> ">=";
            case ">=" -> "<";
            case ">" -> "<=";
            case "<=" -> ">";
            case "==" -> "!=";
            case "!=" -> "==";
            default -> throw new IllegalArgumentException("unknown comparison " + comparison);
        };
    }

    private static boolean holds(long left, String comparison, long right) {
        return switch (comparison) {
            case "<" -> left < right;
            case "<=" -> left <= right;
            case ">" -> left > right;
            case ">=" -> left >= right;
            case "==" -> left == right;
            case "!=" -> left != right;
            default -> throw new IllegalArgumentException("unknown comparison " + comparison);
        };
    }

    private static List<String> strings(Json items) {
        List<String> out = new ArrayList<>();
        for (Json item : items.asList()) {
            out.add(item.asString());
        }
        return out;
    }

    /**
     * One statement of the function, and the row of the table of code it is shown in.
     *
     * <p>kind is "def" (target = expr), "if" (condition, then, otherwise), "while" (condition, then) or
     * "fail". An expression is one operand or `operand op operand` with op one of + - *; a condition is
     * `operand comparison operand`.
     */
    private static final class Statement {
        final String kind;
        final int row;
        String target = "";
        List<String> tokens = List.of();
        List<Statement> then = List.of();
        List<Statement> otherwise = List.of();

        Statement(String kind, int row) {
            this.kind = kind;
            this.row = row;
        }
    }

    /**
     * Turn the statements of the input into Statement objects, adding a line of code for each. A line
     * starts with one dot for each block it is nested in.
     */
    private static List<Statement> parse(Json source, int depth, List<String> labels) {
        String indent = "· ".repeat(depth);
        List<Statement> out = new ArrayList<>();
        for (Json item : source.asList()) {
            Statement statement;
            if (item.has("def")) {
                statement = new Statement("def", labels.size());
                statement.target = item.get("def").asString();
                statement.tokens = strings(item.get("expr"));
                labels.add(indent + statement.target + " = " + String.join(" ", statement.tokens));
            } else if (item.has("if")) {
                statement = new Statement("if", labels.size());
                statement.tokens = strings(item.get("if"));
                labels.add(indent + "if " + String.join(" ", statement.tokens) + ":");
                statement.then = parse(item.get("then"), depth + 1, labels);
                if (item.has("else") && item.get("else").size() > 0) {
                    labels.add(indent + "else:");
                    statement.otherwise = parse(item.get("else"), depth + 1, labels);
                }
            } else if (item.has("while")) {
                statement = new Statement("while", labels.size());
                statement.tokens = strings(item.get("while"));
                labels.add(indent + "while " + String.join(" ", statement.tokens) + ":");
                statement.then = parse(item.get("do"), depth + 1, labels);
            } else {
                statement = new Statement("fail", labels.size());
                labels.add(indent + "fail()");
            }
            out.add(statement);
        }
        return out;
    }

    /**
     * `left comparison right`, where each side is a linear expression over the inputs: a coefficient for
     * each input and then a constant.
     */
    record Constraint(int[] left, String comparison, int[] right) {}

    /** How a path ended, and its condition. */
    record Outcome(String outcome, List<Constraint> condition) {}

    /** The statements still to do in one block of a path, and the index of the next one. */
    private record Frame(List<Statement> statements, int next) {}

    /**
     * The function, its inputs, and what the exploration has found so far.
     *
     * <p>A symbolic value is an array: the coefficient of each input, then a constant. With inputs x and
     * y, [2, -1, 3] is 2*x - y + 3 and [0, 0, 7] is the number 7.
     */
    public static final class Explorer {
        private final Tracer t;
        private final List<String> inputs;
        private final int lo;
        private final int hi;
        final int unroll;
        private final List<Statement> body;
        private final TracedGrid code;
        private final int[] executed;
        private final TracedNodes tree;
        private final TracedSymbolStack condition;
        private final List<Constraint> constraints = new ArrayList<>();
        private List<String> names = new ArrayList<>(); // the variables assigned so far on this path, and their values
        private List<int[]> values = new ArrayList<>();
        int paths = 0;
        int solverCalls = 0;
        final List<int[]> failures = new ArrayList<>(); // an input for each path that reaches fail()
        final List<Outcome> outcomes = new ArrayList<>();
        private int satisfying = 0; // how many points the last call of solve found

        public Explorer(Json input, Tracer t) {
            this.t = t;
            inputs = strings(input.get("inputs"));
            if (inputs.isEmpty() || inputs.size() > 2) {
                throw new IllegalArgumentException("one or two inputs");
            }
            lo = input.get("domain").get(0).asInt();
            hi = input.get("domain").get(1).asInt();
            unroll = input.get("unroll").asInt();
            List<String> labels = new ArrayList<>(List.of("f(" + String.join(", ", inputs) + "):"));
            body = parse(input.get("body"), 0, labels);
            code = t.table("code", labels, List.of("runs"));
            executed = new int[labels.size()];
            tree = t.nodes("paths", "tree");
            condition = t.symbolStack("path condition");
        }

        // -- symbolic values -----------------------------------------------------------

        private int[] constant(int value) {
            int[] out = new int[inputs.size() + 1];
            out[inputs.size()] = value;
            return out;
        }

        private static boolean isConstant(int[] value) {
            for (int k = 0; k < value.length - 1; k++) {
                if (value[k] != 0) {
                    return false;
                }
            }
            return true;
        }

        private int[] operand(String token) {
            if (inputs.contains(token)) {
                int[] value = constant(0);
                value[inputs.indexOf(token)] = 1;
                return value;
            }
            if (names.contains(token)) {
                return values.get(names.indexOf(token));
            }
            if (token.charAt(0) >= 'a' && token.charAt(0) <= 'z') {
                throw new IllegalArgumentException(token + " is read before it is written");
            }
            return constant(Integer.parseInt(token));
        }

        /** The symbolic value of `operand` or `operand op operand`. */
        private int[] evaluate(List<String> tokens) {
            int[] left = operand(tokens.get(0));
            if (tokens.size() == 1) {
                return left;
            }
            int[] right = operand(tokens.get(2));
            int[] out = new int[left.length];
            switch (tokens.get(1)) {
                case "+" -> {
                    for (int k = 0; k < out.length; k++) {
                        out[k] = left[k] + right[k];
                    }
                }
                case "-" -> {
                    for (int k = 0; k < out.length; k++) {
                        out[k] = left[k] - right[k];
                    }
                }
                case "*" -> {
                    if (!isConstant(left) && !isConstant(right)) {
                        throw new IllegalArgumentException("a product of two unknowns is not linear");
                    }
                    int factor = isConstant(left) ? left[left.length - 1] : right[right.length - 1];
                    int[] scaled = isConstant(left) ? right : left;
                    for (int k = 0; k < out.length; k++) {
                        out[k] = factor * scaled[k];
                    }
                }
                default -> throw new IllegalArgumentException("unknown operator " + tokens.get(1));
            }
            return out;
        }

        /** A linear expression as text, such as `x + 3` or `2*x - y`. */
        private String text(int[] value) {
            StringBuilder out = new StringBuilder();
            for (int k = 0; k < inputs.size(); k++) {
                int c = value[k];
                if (c == 0) {
                    continue;
                }
                String term = Math.abs(c) == 1 ? inputs.get(k) : Math.abs(c) + "*" + inputs.get(k);
                if (out.length() == 0) {
                    out.append(c > 0 ? term : "-" + term);
                } else {
                    out.append(c > 0 ? " + " : " - ").append(term);
                }
            }
            int c = value[value.length - 1];
            if (out.length() == 0) {
                return Integer.toString(c);
            }
            if (c > 0) {
                out.append(" + ").append(c);
            } else if (c < 0) {
                out.append(" - ").append(-c);
            }
            return out.toString();
        }

        private String describe(Constraint constraint) {
            return text(constraint.left()) + " " + constraint.comparison() + " " + text(constraint.right());
        }

        // -- the solver ----------------------------------------------------------------

        private boolean satisfied(int[] point) {
            for (Constraint constraint : constraints) {
                long left = constraint.left()[point.length];
                long right = constraint.right()[point.length];
                for (int k = 0; k < point.length; k++) {
                    left += (long) constraint.left()[k] * point[k];
                    right += (long) constraint.right()[k] * point[k];
                }
                if (!holds(left, constraint.comparison(), right)) {
                    return false;
                }
            }
            return true;
        }

        /**
         * Try every combination of input values in the domain, smallest first. Returns the first one that
         * satisfies the whole path condition (or null) and, if countAll, leaves in `satisfying` how many do.
         */
        private int[] solve(boolean countAll) {
            solverCalls++;
            int[] first = null;
            satisfying = 0;
            int[] point = new int[inputs.size()];
            Arrays.fill(point, lo);
            while (true) {
                if (satisfied(point)) {
                    satisfying++;
                    if (first == null) {
                        first = point.clone();
                    }
                    if (!countAll) {
                        break;
                    }
                }
                int k = point.length - 1;
                while (k >= 0 && point[k] == hi) {
                    point[k] = lo;
                    k--;
                }
                if (k < 0) {
                    break;
                }
                point[k]++;
            }
            return first;
        }

        // -- exploration ---------------------------------------------------------------

        /** A path has ended at this node of the tree. */
        private void finish(TracedNode node, String outcome, String state) {
            paths++;
            t.set("paths", paths);
            outcomes.add(new Outcome(outcome, new ArrayList<>(constraints)));
            node.note(outcome);
            node.mark(state);
        }

        /**
         * Add a constraint to the path condition and a child to the tree. If nothing in the domain
         * satisfies the condition any more, the path is dropped and null is returned.
         */
        private TracedNode branch(TracedNode node, String field, String label, Constraint constraint) {
            TracedNode child = tree.create(0, label);
            node.setChild(field, child);
            constraints.add(constraint);
            condition.push(describe(constraint));
            int[] model = solve(false);
            t.set("solver calls", solverCalls);
            if (model == null) {
                child.note("unsat");
                child.mark("rejected");
                leave();
                return null;
            }
            return child;
        }

        /** Back out of the branch taken last. */
        private void leave() {
            constraints.remove(constraints.size() - 1);
            condition.pop();
        }

        /** The frames below the top one, followed by two more. */
        private static List<Frame> extended(List<Frame> below, Frame first, Frame second) {
            List<Frame> out = new ArrayList<>(below);
            out.add(first);
            out.add(second);
            return out;
        }

        /**
         * Run the statements still to do on this path. `work` is a stack of frames; `unrolled` counts the
         * loop iterations taken so far on this path.
         */
        private void explore(List<Frame> work, TracedNode node, int unrolled) {
            while (!work.isEmpty()) {
                List<Statement> statements = work.get(work.size() - 1).statements();
                int k = work.get(work.size() - 1).next();
                if (k == statements.size()) {
                    work.remove(work.size() - 1);
                    continue;
                }
                work.set(work.size() - 1, new Frame(statements, k + 1));
                Statement statement = statements.get(k);
                executed[statement.row]++;
                code.set(statement.row, 0, executed[statement.row]);
                if (statement.kind.equals("def")) {
                    int[] value = evaluate(statement.tokens);
                    if (names.contains(statement.target)) {
                        values.set(names.indexOf(statement.target), value);
                    } else {
                        names.add(statement.target);
                        values.add(value);
                    }
                    t.set(statement.target, text(value));
                    continue;
                }
                if (statement.kind.equals("fail")) {
                    int[] model = solve(true);
                    t.set("solver calls", solverCalls);
                    failures.add(model);
                    finish(node, "BUG", "target");
                    int total = 1;
                    List<String> found = new ArrayList<>();
                    for (int i = 0; i < inputs.size(); i++) {
                        total *= hi - lo + 1;
                        found.add(inputs.get(i) + " = " + model[i]);
                    }
                    t.note("fail() is reached. Solving the path condition gives " + String.join(", ", found) + "; "
                            + satisfying + " of the " + total + " possible inputs take this path");
                    return;
                }
                int[] left = evaluate(List.of(statement.tokens.get(0)));
                int[] right = evaluate(List.of(statement.tokens.get(2)));
                String comparison = statement.tokens.get(1);
                boolean loop = statement.kind.equals("while");
                if (isConstant(left) && isConstant(right)) {
                    // Nothing unknown in the condition: only one way to go, and no fork.
                    if (holds(left[left.length - 1], comparison, right[right.length - 1])) {
                        if (loop) {
                            if (unrolled == unroll) {
                                finish(node, "cut", "frontier");
                                return;
                            }
                            unrolled++;
                            work.set(work.size() - 1, new Frame(statements, k)); // after the body, test again
                        }
                        work.add(new Frame(statement.then, 0));
                    } else if (!loop) {
                        work.add(new Frame(statement.otherwise, 0));
                    }
                    continue;
                }
                List<String> namesAtFork = new ArrayList<>(names);
                List<int[]> valuesAtFork = new ArrayList<>(values);
                List<Frame> below = new ArrayList<>(work.subList(0, work.size() - 1));
                String source = statement.tokens.get(0) + comparison + statement.tokens.get(2);
                TracedNode child = branch(node, "0", source, new Constraint(left, comparison, right));
                if (child != null) {
                    if (loop && unrolled == unroll) {
                        finish(child, "cut", "frontier");
                    } else if (loop) {
                        explore(extended(below, new Frame(statements, k), new Frame(statement.then, 0)), child,
                                unrolled + 1);
                    } else {
                        explore(extended(below, new Frame(statements, k + 1), new Frame(statement.then, 0)), child,
                                unrolled);
                    }
                    leave();
                }
                for (int i = 0; i < names.size(); i++) { // the other branch starts from the values at the fork
                    if (i >= namesAtFork.size()) {
                        t.set(names.get(i), null);
                    } else if (!Arrays.equals(values.get(i), valuesAtFork.get(i))) {
                        t.set(namesAtFork.get(i), text(valuesAtFork.get(i)));
                    }
                }
                names = namesAtFork;
                values = valuesAtFork;
                source = statement.tokens.get(0) + negated(comparison) + statement.tokens.get(2);
                child = branch(node, "1", source, new Constraint(left, negated(comparison), right));
                if (child != null) {
                    explore(extended(below, new Frame(statements, k + 1), new Frame(statement.otherwise, 0)), child,
                            unrolled);
                    leave();
                }
                return;
            }
            finish(node, "ok", "done");
        }

        public void run() {
            TracedNode root = tree.create(0, "start");
            explore(new ArrayList<>(List.of(new Frame(body, 0))), root, 0);
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Ends normally");
        t.legend("target", "Reaches fail()");
        t.legend("rejected", "No input takes this path");
        t.legend("frontier", "Cut off: loop limit reached");
        Explorer explorer = new Explorer(input, t);
        explorer.run();
        long cut = explorer.outcomes.stream().filter(o -> o.outcome().equals("cut")).count();
        String summary = explorer.paths + " paths explored with " + explorer.solverCalls + " solver calls; "
                + explorer.failures.size() + " reach fail()";
        if (cut > 0) {
            summary += "; " + cut + " cut off after " + explorer.unroll
                    + " loop iterations, so longer runs were not examined";
        }
        t.note(summary);
    }
}

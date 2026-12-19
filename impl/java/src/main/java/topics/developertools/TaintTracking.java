// Taint tracking: mark what untrusted sources return, carry the mark through assignments, joins and
// calls without running the program, and report every path by which it reaches a call that acts. One
// real run of the program then shows which of the reported flows actually happen.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

public final class TaintTracking {
    private TaintTracking() {}

    /**
     * A variable (its column in the table), a number, or a piece of text. variable is -1 for a literal;
     * number is null for a variable or for text.
     */
    record Operand(int variable, Integer number) {}

    /** A flow from a source to a sink: the taint label, and the row of the sink. */
    record Flow(int label, int row) {}

    /**
     * One statement and its row in the table of code.
     *
     * <p>kind is "def" (target = operand, or target = operand + operand), "call" (a call, with or
     * without a target) or "if" (`operand comparison operand`, then, otherwise).
     */
    static final class Statement {
        final String kind;
        final int row;
        int target = -1;
        String callee = "";
        List<Operand> operands = new ArrayList<>();
        String comparison = "";
        List<Statement> then = List.of();
        List<Statement> otherwise = List.of();

        Statement(String kind, int row) {
            this.kind = kind;
            this.row = row;
        }
    }

    /** A helper function: parameters, body and the variable it returns. */
    static final class Function {
        final String name;
        final List<Integer> params = new ArrayList<>();
        final List<Integer> locals = new ArrayList<>();
        List<Statement> body = List.of();
        int result = -1;
        int headerRow = -1;
        int returnRow = -1;

        Function(String name) {
            this.name = name;
        }
    }

    private static List<String> strings(Json items) {
        List<String> out = new ArrayList<>();
        for (Json item : items.asList()) {
            out.add(item.asString());
        }
        return out;
    }

    /** A main body and helper functions, turned into statements, lines of code and variables. */
    static final class Program {
        final List<String> sources;
        final List<String> sanitisers;
        final List<String> sinks;
        final List<String> labels = new ArrayList<>(); // the lines of code
        final List<String> variables = new ArrayList<>(); // every variable of the main body, then of each function
        final List<Integer> scope = new ArrayList<>(); // which function each variable belongs to, -1 for the main body
        final List<Integer> sourceRows = new ArrayList<>(); // taint label k comes from the source on sourceRows[k]
        final List<Function> functions = new ArrayList<>();
        final List<Statement> body;

        Program(Json input) {
            sources = strings(input.get("sources"));
            sanitisers = strings(input.get("sanitisers"));
            sinks = strings(input.get("sinks"));
            List<Json> specs = input.has("functions") ? input.get("functions").asList() : List.of();
            for (Json spec : specs) {
                functions.add(new Function(spec.get("name").asString()));
            }
            body = parse(input.get("body"), -1, 0);
            for (int k = 0; k < specs.size(); k++) {
                Json spec = specs.get(k);
                Function function = functions.get(k);
                List<String> parameters = strings(spec.get("params"));
                function.headerRow = labels.size();
                labels.add("def " + function.name + "(" + String.join(", ", parameters) + "):");
                for (String name : parameters) {
                    function.params.add(variable(name, k));
                }
                function.body = parse(spec.get("body"), k, 1);
                function.result = variable(spec.get("result").asString(), k);
                function.returnRow = labels.size();
                labels.add("  return " + spec.get("result").asString());
                for (int v = 0; v < variables.size(); v++) {
                    if (scope.get(v) == k) {
                        function.locals.add(v);
                    }
                }
            }
            for (int row = 0; row < labels.size(); row++) {
                labels.set(row, (row + 1) + ": " + labels.get(row));
            }
        }

        /** The column of a variable, adding one the first time the name is met in its scope. */
        private int variable(String name, int inScope) {
            for (int v = 0; v < variables.size(); v++) {
                if (variables.get(v).equals(name) && scope.get(v) == inScope) {
                    return v;
                }
            }
            variables.add(name);
            scope.add(inScope);
            return variables.size() - 1;
        }

        private Operand operand(String token, int inScope) {
            char first = token.charAt(0);
            if (first >= 'a' && first <= 'z') {
                return new Operand(variable(token, inScope), null);
            }
            if (first == '-' || (first >= '0' && first <= '9')) {
                return new Operand(-1, Integer.parseInt(token));
            }
            return new Operand(-1, null);
        }

        Function function(String name) {
            for (Function function : functions) {
                if (function.name.equals(name)) {
                    return function;
                }
            }
            return null;
        }

        private List<Statement> parse(Json source, int inScope, int depth) {
            String indent = "  ".repeat(depth);
            List<Statement> out = new ArrayList<>();
            for (Json item : source.asList()) {
                int row = labels.size();
                Statement statement;
                if (item.has("if")) {
                    statement = new Statement("if", row);
                    List<String> condition = strings(item.get("if"));
                    statement.operands.add(operand(condition.get(0), inScope));
                    statement.operands.add(operand(condition.get(2), inScope));
                    statement.comparison = condition.get(1);
                    labels.add(indent + "if " + String.join(" ", condition) + ":");
                    statement.then = parse(item.get("then"), inScope, depth + 1);
                    if (item.has("else") && item.get("else").size() > 0) {
                        labels.add(indent + "else:");
                        statement.otherwise = parse(item.get("else"), inScope, depth + 1);
                    }
                } else if (item.has("call")) {
                    statement = new Statement("call", row);
                    statement.callee = item.get("call").asString();
                    List<String> arguments = strings(item.get("args"));
                    for (String token : arguments) {
                        statement.operands.add(operand(token, inScope));
                    }
                    String text = statement.callee + "(" + String.join(", ", arguments) + ")";
                    if (item.has("def")) {
                        text = item.get("def").asString() + " = " + text;
                    }
                    if (sources.contains(statement.callee)) {
                        sourceRows.add(row);
                    }
                    labels.add(indent + text);
                    if (item.has("def")) {
                        statement.target = variable(item.get("def").asString(), inScope);
                    }
                } else {
                    statement = new Statement("def", row);
                    List<String> tokens = strings(item.get("expr"));
                    for (int k = 0; k < tokens.size(); k += 2) {
                        statement.operands.add(operand(tokens.get(k), inScope));
                    }
                    labels.add(indent + item.get("def").asString() + " = " + String.join(" ", tokens));
                    statement.target = variable(item.get("def").asString(), inScope);
                }
                out.add(statement);
            }
            return out;
        }
    }

    /**
     * Follow taint through the program text. Both arms of every `if` are followed, and what either
     * leaves tainted stays tainted after it.
     *
     * <p>state[v][k] says how taint label k reached variable v: the number of the last step of its
     * route, or -1 if it has not. A step is a cell of the table, and the step before it.
     */
    static final class StaticAnalysis {
        private final Program program;
        private final TracedGrid table;
        private final TracedGrid flows;
        private final Tracer t;
        private final int count;
        private final List<Integer> stepRow = new ArrayList<>();
        private final List<Integer> stepColumn = new ArrayList<>();
        private final List<Integer> stepBefore = new ArrayList<>();
        private int[][] state;
        final List<Flow> found = new ArrayList<>(); // the flows reported
        private final List<String> calling = new ArrayList<>();

        StaticAnalysis(Program program, TracedGrid table, TracedGrid flows, Tracer t) {
            this.program = program;
            this.table = table;
            this.flows = flows;
            this.t = t;
            count = program.sourceRows.size();
            state = new int[program.variables.size()][];
            for (int v = 0; v < state.length; v++) {
                state[v] = clean();
            }
        }

        private int[] clean() {
            int[] labels = new int[count];
            Arrays.fill(labels, -1);
            return labels;
        }

        private int step(int row, int column, int before) {
            stepRow.add(row);
            stepColumn.add(column);
            stepBefore.add(before);
            return stepRow.size() - 1;
        }

        /** Write which sources taint variable v into its cell on a line. */
        private void show(int row, int v) {
            List<String> numbers = new ArrayList<>();
            for (int k = 0; k < count; k++) {
                if (state[v][k] != -1) {
                    numbers.add(Integer.toString(k + 1));
                }
            }
            if (!numbers.isEmpty()) {
                table.setText(row, v, "S" + String.join(",", numbers));
                table.mark(row, v, "target");
            } else {
                table.setText(row, v, "ok");
                table.mark(row, v, "done");
            }
        }

        /** The target carries every label that some operand carries. */
        private void assign(int row, int target, List<Operand> operands) {
            int[] merged = clean();
            for (Operand operand : operands) {
                if (operand.variable() != -1) {
                    for (int k = 0; k < count; k++) {
                        if (merged[k] == -1 && state[operand.variable()][k] != -1) {
                            merged[k] = step(row, target, state[operand.variable()][k]);
                        }
                    }
                }
            }
            state[target] = merged;
            show(row, target);
        }

        /** A sink is called: each label on an argument is a flow from its source to here. */
        private void report(Statement statement) {
            for (Operand operand : statement.operands) {
                if (operand.variable() == -1) {
                    continue;
                }
                show(statement.row, operand.variable());
                for (int k = 0; k < count; k++) {
                    int last = state[operand.variable()][k];
                    Flow flow = new Flow(k, statement.row);
                    if (last == -1 || found.contains(flow)) {
                        continue;
                    }
                    found.add(flow);
                    List<String> route = new ArrayList<>();
                    while (last != -1) {
                        table.mark(stepRow.get(last), stepColumn.get(last), "path");
                        route.add(Integer.toString(stepRow.get(last) + 1));
                        last = stepBefore.get(last);
                    }
                    Collections.reverse(route);
                    int steps = route.size();
                    route.add(Integer.toString(statement.row + 1));
                    int row = flows.addRow("S" + (k + 1) + " to " + statement.callee + "(): lines "
                            + String.join(" > ", route));
                    flows.set(row, 0, steps);
                    t.note("Flow: what the source on line " + (program.sourceRows.get(k) + 1) + " returned can reach "
                            + statement.callee + "() on line " + (statement.row + 1));
                }
            }
        }

        private void call(Statement statement) {
            int row = statement.row;
            if (program.sources.contains(statement.callee)) {
                if (statement.target != -1) {
                    int k = program.sourceRows.indexOf(row);
                    state[statement.target] = clean();
                    state[statement.target][k] = step(row, statement.target, -1);
                    show(row, statement.target);
                }
                return;
            }
            if (program.sinks.contains(statement.callee)) {
                report(statement);
            }
            Function function = program.function(statement.callee);
            if (function != null) {
                if (calling.contains(function.name)) {
                    throw new IllegalArgumentException("recursion is not supported");
                }
                calling.add(function.name);
                List<int[]> arriving = new ArrayList<>(); // read every argument before any parameter is written
                for (Operand operand : statement.operands) {
                    arriving.add(operand.variable() == -1 ? clean() : state[operand.variable()]);
                }
                for (int v : function.locals) {
                    state[v] = clean();
                }
                for (int p = 0; p < function.params.size(); p++) {
                    int parameter = function.params.get(p);
                    int[] labels = clean();
                    for (int k = 0; k < count; k++) {
                        int before = arriving.get(p)[k];
                        labels[k] = before == -1 ? -1 : step(function.headerRow, parameter, before);
                    }
                    state[parameter] = labels;
                    show(function.headerRow, parameter);
                }
                block(function.body);
                show(function.returnRow, function.result);
                calling.remove(calling.size() - 1);
                if (statement.target != -1) {
                    assign(row, statement.target, List.of(new Operand(function.result, null)));
                }
                return;
            }
            if (statement.target == -1) {
                return;
            }
            if (program.sanitisers.contains(statement.callee) || program.sinks.contains(statement.callee)) {
                state[statement.target] = clean(); // whatever went in, the result is clean
                show(row, statement.target);
            } else {
                assign(row, statement.target, statement.operands); // an unknown function: assume the worst
            }
        }

        void block(List<Statement> statements) {
            for (Statement statement : statements) {
                if (statement.kind.equals("def")) {
                    assign(statement.row, statement.target, statement.operands);
                } else if (statement.kind.equals("call")) {
                    call(statement);
                } else {
                    int[][] before = new int[state.length][];
                    for (int v = 0; v < state.length; v++) {
                        before[v] = state[v].clone();
                    }
                    block(statement.then);
                    int[][] afterThen = state;
                    state = before;
                    block(statement.otherwise);
                    for (int v = 0; v < state.length; v++) { // tainted after the `if` when tainted at the end of either arm
                        for (int k = 0; k < count; k++) {
                            if (afterThen[v][k] != -1) {
                                state[v][k] = afterThen[v][k];
                            }
                        }
                    }
                }
            }
        }
    }

    /**
     * Execute the program once, with a set of taint labels beside every value.
     *
     * <p>A value is a number, or null for text, whose content is not modelled.
     */
    static final class RealRun {
        private final Program program;
        private final TracedGrid table;
        private final int ran; // the column that shows which lines ran
        private final Integer[] value;
        private final int[] taint; // bit k is set when label k is on the value
        final List<Flow> happened = new ArrayList<>(); // every tainted sink call
        private int depth = 0;

        RealRun(Program program, TracedGrid table) {
            this.program = program;
            this.table = table;
            ran = program.variables.size();
            value = new Integer[program.variables.size()];
            taint = new int[program.variables.size()];
        }

        private Integer valueOf(Operand operand) {
            return operand.variable() == -1 ? operand.number() : value[operand.variable()];
        }

        private int taintOf(Operand operand) {
            return operand.variable() == -1 ? 0 : taint[operand.variable()];
        }

        private boolean compare(Statement statement) {
            Integer left = valueOf(statement.operands.get(0));
            Integer right = valueOf(statement.operands.get(1));
            if (left == null || right == null) {
                throw new IllegalArgumentException("a condition must compare numbers");
            }
            return switch (statement.comparison) {
                case "==" -> left.intValue() == right.intValue();
                case "!=" -> left.intValue() != right.intValue();
                case "<" -> left < right;
                case ">" -> left > right;
                default -> throw new IllegalArgumentException("unknown comparison " + statement.comparison);
            };
        }

        void block(List<Statement> statements) {
            for (Statement statement : statements) {
                table.setText(statement.row, ran, "✓");
                if (statement.kind.equals("if")) {
                    block(compare(statement) ? statement.then : statement.otherwise);
                    continue;
                }
                Integer result = null;
                int labels = 0;
                for (int k = 0; k < statement.operands.size(); k++) {
                    Integer number = valueOf(statement.operands.get(k));
                    labels |= taintOf(statement.operands.get(k));
                    if (statement.kind.equals("def")) { // a sum of numbers is a number; anything else is text
                        if (k == 0) {
                            result = number;
                        } else {
                            result = result == null || number == null ? null : Integer.valueOf(result + number);
                        }
                    }
                }
                if (statement.kind.equals("call")) {
                    Function function = program.function(statement.callee);
                    if (program.sources.contains(statement.callee)) {
                        labels = 1 << program.sourceRows.indexOf(statement.row);
                    } else if (program.sinks.contains(statement.callee)) {
                        for (int k = 0; k < program.sourceRows.size(); k++) {
                            Flow flow = new Flow(k, statement.row);
                            if ((labels >> k & 1) != 0 && !happened.contains(flow)) {
                                happened.add(flow);
                            }
                        }
                        labels = 0;
                    } else if (program.sanitisers.contains(statement.callee)) {
                        labels = 0;
                    } else if (function != null) {
                        depth++;
                        if (depth > 20) {
                            throw new IllegalArgumentException("recursion is not supported");
                        }
                        List<Integer> values = new ArrayList<>();
                        List<Integer> taints = new ArrayList<>();
                        for (Operand operand : statement.operands) {
                            values.add(valueOf(operand));
                            taints.add(taintOf(operand));
                        }
                        for (int p = 0; p < function.params.size(); p++) {
                            value[function.params.get(p)] = values.get(p);
                            taint[function.params.get(p)] = taints.get(p);
                        }
                        table.setText(function.headerRow, ran, "✓");
                        block(function.body);
                        table.setText(function.returnRow, ran, "✓");
                        result = value[function.result];
                        labels = taint[function.result];
                        depth--;
                    }
                }
                if (statement.target != -1) {
                    value[statement.target] = result;
                    taint[statement.target] = labels;
                }
            }
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "Tainted");
        t.legend("done", "Clean");
        t.legend("path", "On a reported flow");
        t.legend("visited", "Did not happen in the run");
        Program program = new Program(input);
        List<String> columns = new ArrayList<>(program.variables);
        columns.add("ran");
        TracedGrid table = t.table("code", program.labels, columns);
        TracedGrid flows = t.table("flows", List.of(), List.of("steps", "in the run"));
        StaticAnalysis analysis = new StaticAnalysis(program, table, flows, t);
        analysis.block(program.body);
        if (analysis.found.isEmpty()) {
            t.note("No tainted value reaches a sink on any path through the program");
        }
        t.note("Now one real run of the program, to see which lines execute and what the sinks really receive");
        RealRun real = new RealRun(program, table);
        real.block(program.body);
        int confirmed = 0;
        for (int k = 0; k < analysis.found.size(); k++) {
            if (real.happened.contains(analysis.found.get(k))) {
                confirmed++;
                flows.setText(k, 1, "yes");
                flows.mark(k, 1, "target");
            } else {
                flows.setText(k, 1, "no");
                flows.mark(k, 1, "visited");
            }
        }
        t.set("flows reported", analysis.found.size());
        t.set("flows in the run", confirmed);
        if (confirmed < analysis.found.size()) {
            t.note("A reported flow did not happen: the analysis follows both arms of every branch, whatever the "
                    + "condition says. It may raise a false alarm, but it does not miss a flow");
        }
    }
}

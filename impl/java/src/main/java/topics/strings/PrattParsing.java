// Pratt parsing: one loop parses every operator. Each operator has a left and a right binding
// power; the loop keeps extending the expression on its left while the next operator binds at
// least as tightly as the caller asked for. The tree is then compiled to the bytecode of a stack
// machine, which runs it.
//
// Expressions hold whole numbers, + - * ^, prefix minus, parentheses and calls of max, min and abs.
package topics.strings;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedStack;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

public final class PrattParsing {
    private PrattParsing() {}

    private static final int LEFT = 0, RIGHT = 1; // the columns of the binding power table
    private static final List<String> ROWS = List.of("+ -", "*", "^", "prefix -", "call (");
    private static final int ADD = 0, MUL = 1, POW = 2, PREFIX = 3, CALL = 4;
    private static final int[][] POWERS = {{10, 11}, {20, 21}, {31, 30}, {0, 25}, {40, 0}}; // ^ binds right to left: its right power is lower

    private static String opcode(String op) {
        switch (op) {
            case "+":
                return "add";
            case "-":
                return "sub";
            case "*":
                return "mul";
            default:
                return "pow";
        }
    }

    private static boolean isDigit(char ch) {
        return ch >= '0' && ch <= '9';
    }

    private static boolean isLetter(char ch) {
        return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
    }

    /** A token of the source and where it starts and ends (inclusive). */
    record Token(String text, int start, int end) {}

    /** The tokens of the source, each with where it starts and ends (inclusive). */
    static List<Token> tokenize(String source) {
        List<Token> tokens = new ArrayList<>();
        int i = 0;
        while (i < source.length()) {
            int start = i;
            if (source.charAt(i) == ' ') {
                i++;
                continue;
            }
            if (isDigit(source.charAt(i))) {
                while (i < source.length() && isDigit(source.charAt(i))) i++;
            } else if (isLetter(source.charAt(i))) {
                while (i < source.length() && isLetter(source.charAt(i))) i++;
            } else {
                i++;
            }
            tokens.add(new Token(source.substring(start, i), start, i - 1));
        }
        return tokens;
    }

    /** Parses the tokens into a tree of nodes, reading binding powers from the table. */
    static final class Parser {
        private final TracedText text;
        private final TracedGrid powers;
        private final Tracer t;
        private final List<Token> tokens;
        private int next;
        final TracedNodes tree;
        final Map<Integer, String> kinds = new HashMap<>(); // what each node of the tree stands for, by node id
        final Map<Integer, String> labels = new HashMap<>(); // and the text it shows

        Parser(TracedText text, TracedGrid powers, Tracer t) {
            this.text = text;
            this.powers = powers;
            this.t = t;
            this.tokens = tokenize(text.toString());
            this.next = 0;
            this.tree = t.nodes("tree", "tree");
        }

        private String peek() {
            return next < tokens.size() ? tokens.get(next).text() : "";
        }

        /** Consume the next token and show it consumed. */
        private String take() {
            Token token = tokens.get(next);
            next++;
            text.range("token", token.start(), token.end());
            for (int i = token.start(); i <= token.end(); i++) text.mark(i, "done");
            return token.text();
        }

        private void expect(String token) {
            if (!peek().equals(token)) throw new IllegalStateException("expected " + token + " at token " + next);
            take();
        }

        private TracedNode node(String kind, String label, int value, List<TracedNode> children) {
            TracedNode made = tree.create(value, label);
            kinds.put(made.id(), kind);
            labels.put(made.id(), label);
            if (!children.isEmpty()) made.setChildren(children);
            return made;
        }

        /** Parse an expression whose operators all bind at least {@code minPower} tightly to their left. */
        private TracedNode expression(int minPower) {
            t.enter("expression", "min_power", minPower);
            String token = take();
            // The token that starts an expression: a number, a name, a prefix minus or an opening parenthesis.
            TracedNode left;
            if (isDigit(token.charAt(0))) {
                left = node("number", token, Integer.parseInt(token), List.of());
            } else if (isLetter(token.charAt(0))) {
                left = node("name", token, 0, List.of());
            } else if (token.equals("-")) {
                int power = powers.get(PREFIX, RIGHT);
                TracedNode negation = node("neg", "neg", 0, List.of());
                TracedNode operand = expression(power);
                negation.setChildren(List.of(operand));
                left = negation;
            } else if (token.equals("(")) {
                left = expression(0);
                expect(")");
            } else {
                throw new IllegalStateException("unexpected " + token);
            }
            // Operators that follow: each takes what is on its left if it binds tightly enough.
            while (List.of("+", "-", "*", "^", "(").contains(peek())) {
                String op = peek();
                int row = op.equals("(") ? CALL : (op.equals("+") || op.equals("-") ? ADD : (op.equals("*") ? MUL : POW));
                int power = powers.get(row, LEFT);
                if (power < minPower) {
                    // The operator waiting in the caller binds more tightly: it takes `left`.
                    t.note(op + " binds with " + power + " < " + minPower
                            + ": return, and the operator before takes the operand");
                    break;
                }
                take();
                if (op.equals("(")) {
                    TracedNode call = node("call", labels.get(left.id()) + "()", 0, List.of(left));
                    List<TracedNode> arguments = new ArrayList<>(List.of(left));
                    if (!peek().equals(")")) {
                        arguments.add(expression(0));
                        call.setChildren(arguments);
                        while (peek().equals(",")) {
                            take();
                            arguments.add(expression(0));
                            call.setChildren(arguments);
                        }
                    }
                    expect(")");
                    left = call;
                } else {
                    int rightPower = powers.get(row, RIGHT);
                    TracedNode binary = node("binary", op, 0, List.of(left));
                    TracedNode right = expression(rightPower);
                    binary.setChildren(List.of(left, right));
                    left = binary;
                }
            }
            t.exit();
            return left;
        }

        TracedNode parse() {
            TracedNode root = expression(0);
            if (next < tokens.size()) throw new IllegalStateException("unexpected " + peek() + " after the expression");
            text.range("token", 1, 0);
            return root;
        }
    }

    /** One instruction of the stack machine. */
    record Instruction(String op, int argument) {}

    /** Post-order: the code of the operands, then the instruction that combines them. */
    static void compileTree(TracedNode node, Parser parser, TracedGrid code, List<Instruction> program) {
        String kind = parser.kinds.get(node.id());
        List<TracedNode> children = node.children();
        if (kind.equals("number")) {
            emit(code, program, "push", node.peek());
        } else if (kind.equals("neg")) {
            compileTree(children.get(0), parser, code, program);
            emit(code, program, "neg", 0);
        } else if (kind.equals("binary")) {
            compileTree(children.get(0), parser, code, program);
            compileTree(children.get(1), parser, code, program);
            emit(code, program, opcode(parser.labels.get(node.id())), 0);
        } else if (kind.equals("call")) {
            for (int i = 1; i < children.size(); i++) compileTree(children.get(i), parser, code, program);
            children.get(0).mark("path");  // the name of the function, compiled into the call instruction
            emit(code, program, parser.labels.get(children.get(0).id()), children.size() - 1);
        } else {
            throw new IllegalStateException(parser.labels.get(node.id()) + " is not called");
        }
        node.mark("path");
    }

    /** Append an instruction: its operation and, for push and calls, its argument. */
    static void emit(TracedGrid code, List<Instruction> program, String op, int argument) {
        int row = code.addRow(String.valueOf(program.size()));
        code.setText(row, 0, op);
        if (List.of("push", "max", "min", "abs").contains(op)) code.set(row, 1, argument);
        program.add(new Instruction(op, argument));
    }

    private static int power(int base, int exponent) {
        int result = 1;
        for (int k = 0; k < exponent; k++) result *= base;
        return result;
    }

    /** Run the bytecode: every instruction takes its operands off the stack and pushes its result. */
    static int execute(TracedGrid code, List<Instruction> program, Tracer t) {
        TracedStack stack = t.stack("stack");
        for (int pc = 0; pc < program.size(); pc++) {
            if (pc > 0) code.mark(pc - 1, 0, "done");
            code.mark(pc, 0, "active");
            String op = program.get(pc).op();
            int argument = program.get(pc).argument();
            if (op.equals("push")) {
                stack.push(argument);
            } else if (op.equals("neg")) {
                stack.push(-stack.pop());
            } else if (op.equals("max") || op.equals("min") || op.equals("abs")) {
                int best = stack.pop();
                for (int k = 0; k < argument - 1; k++) {
                    int value = stack.pop();
                    if ((op.equals("max") && value > best) || (op.equals("min") && value < best)) best = value;
                }
                if (op.equals("abs") && best < 0) best = -best;
                stack.push(best);
            } else {
                int b = stack.pop(); // the right operand is on top
                int a = stack.pop();
                if (op.equals("add")) {
                    stack.push(a + b);
                } else if (op.equals("sub")) {
                    stack.push(a - b);
                } else if (op.equals("mul")) {
                    stack.push(a * b);
                } else {
                    stack.push(power(a, b));
                }
            }
        }
        code.mark(program.size() - 1, 0, "done");
        return stack.pop();
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Read");
        t.legend("path", "Compiled");
        TracedGrid powers = t.table("binding powers", ROWS, List.of("left", "right"));
        for (int row = 0; row < ROWS.size(); row++) {
            if (row == PREFIX) {
                powers.setText(row, LEFT, "-");
            } else {
                powers.set(row, LEFT, POWERS[row][0]);
            }
            if (row == CALL) {
                powers.setText(row, RIGHT, "-");
            } else {
                powers.set(row, RIGHT, POWERS[row][1]);
            }
        }
        TracedText text = t.text("source", input.get("expression").asString());
        Parser parser = new Parser(text, powers, t);
        TracedNode root = parser.parse();
        t.note("Compile the tree in post-order: operands first, then the operation that uses them");
        TracedGrid code = t.table("bytecode", List.of(), List.of("op", "arg"));
        List<Instruction> program = new ArrayList<>();
        compileTree(root, parser, code, program);
        int result = execute(code, program, t);
        t.set("result", result);
    }
}

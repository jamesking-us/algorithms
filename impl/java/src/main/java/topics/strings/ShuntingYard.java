// Shunting-yard: turn an infix expression into postfix with a stack of operators, then evaluate the postfix with a stack of values.
package topics.strings;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedStack;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ShuntingYard {
    private ShuntingYard() {}

    /** How tightly each operator binds. "(" binds least of all, so nothing is ever popped past it. */
    private static int precedence(char symbol) {
        return switch (symbol) {
            case '(' -> 0;
            case '+', '-' -> 1;
            case '*' -> 2;
            default -> 3; // '^'
        };
    }

    private static final char RIGHT_ASSOCIATIVE = '^'; // 2^3^2 is 2^(3^2); the others group to the left: 8-3-2 is (8-3)-2

    private static boolean isDigit(char c) {
        return c >= '0' && c <= '9';
    }

    /** An operator taken off the stack, and where it stands in the expression. */
    private record Popped(char symbol, int position) {}

    /** A linked stack of operators. Each node shows its operator and holds its precedence. */
    private static final class OperatorStack {
        private final TracedNodes nodes;
        private TracedNode top = null;
        private final List<Character> symbols = new ArrayList<>(); // the operators from bottom to top, untraced
        private final List<Integer> positions = new ArrayList<>(); // and where each stands in the expression

        OperatorStack(Tracer t) {
            nodes = t.nodes("operators", "list");
        }

        boolean isEmpty() {
            return top == null;
        }

        void push(char symbol, int position) {
            TracedNode node = nodes.create(precedence(symbol), String.valueOf(symbol));
            if (top != null) {
                node.setNext(top);
            }
            top = node;
            nodes.pointer("top", node);
            symbols.add(symbol);
            positions.add(position);
        }

        /** Take the top operator off: its symbol and where it stands in the expression. */
        Popped pop() {
            TracedNode node = top;
            top = node.next();
            nodes.pointer("top", top);
            nodes.free(node);
            int last = symbols.size() - 1;
            return new Popped(symbols.remove(last), positions.remove(last));
        }

        int topPrecedence() {
            return top.value();
        }
    }

    /**
     * Read the infix expression once, left to right. Numbers go straight to the output; operators wait on the stack.
     *
     * <p>An operator waits until one that binds less tightly arrives, so everything popped before
     * it binds at least as tightly and belongs in the output first.
     */
    public static TracedText toPostfix(TracedText expression, Tracer t) {
        TracedText output = t.text("output", "");
        output.align(expression, 0);
        OperatorStack operators = new OperatorStack(t);

        Runnable popToOutput = () -> {
            Popped popped = operators.pop();
            output.append(String.valueOf(popped.symbol()));
            expression.mark(popped.position(), "done");
        };

        for (int i = 0; i < expression.size(); i++) {
            expression.pointer("i", i);
            char token = expression.get(i);
            if (isDigit(token)) {
                output.append(String.valueOf(token));
                expression.mark(i, "done");
            } else if (token == '(') {
                operators.push(token, i);
                expression.mark(i, "frontier");
            } else if (token == ')') {
                while (operators.topPrecedence() != precedence('(')) {
                    popToOutput.run();
                }
                int opening = operators.pop().position(); // parentheses never reach the output
                expression.mark(opening, "rejected");
                expression.mark(i, "rejected");
            } else {
                int mine = precedence(token);
                while (!operators.isEmpty()) {
                    int above = operators.topPrecedence();
                    if (above < mine || (above == mine && token == RIGHT_ASSOCIATIVE)) {
                        break;
                    }
                    popToOutput.run();
                }
                operators.push(token, i);
                expression.mark(i, "frontier");
            }
        }
        expression.pointer("i", -1);
        while (!operators.isEmpty()) {
            popToOutput.run();
        }
        return output;
    }

    private static int apply(char op, int a, int b) {
        if (op == '+') return a + b;
        if (op == '-') return a - b;
        if (op == '*') return a * b;
        int power = 1; // '^': b is never negative
        for (int k = 0; k < b; k++) power *= a;
        return power;
    }

    /** Evaluate postfix with a stack of values: a number is pushed; an operator pops two and pushes the result. */
    public static int evaluate(TracedText postfix, Tracer t) {
        TracedStack values = t.stack("values");
        for (int i = 0; i < postfix.size(); i++) {
            postfix.pointer("i", i);
            char token = postfix.get(i);
            if (isDigit(token)) {
                values.push(token - '0');
            } else {
                int b = values.pop(); // the right operand is on top
                int a = values.pop();
                values.push(apply(token, a, b));
            }
        }
        postfix.pointer("i", -1);
        return values.pop();
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "On the stack");
        t.legend("done", "In the output");
        t.legend("rejected", "Dropped");
        TracedText expression = t.text("expression", input.get("expression").asString());
        t.note("Precedence: ^ binds tightest, then *, then + and -. Equal operators group to the left, except ^");
        TracedText postfix = toPostfix(expression, t);
        t.note("The postfix needs no parentheses and no precedence: evaluate it left to right with a stack of values");
        int result = evaluate(postfix, t);
        t.set("result", result);
    }
}

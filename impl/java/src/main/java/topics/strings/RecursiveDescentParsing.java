// Recursive descent: one function per rule of the grammar, each calling the others, build the parse tree of an expression.
package topics.strings;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Parses and evaluates expressions of single digits, +, -, * and parentheses.
 *
 * <pre>
 * expr   = term { ("+" | "-") term }
 * term   = factor { "*" factor }
 * factor = digit | "(" expr ")"
 * </pre>
 *
 * <p>Each rule is a method. A call of a method adds a node for its rule under the node of the
 * rule that called it, so the tree grows as the calls go deeper.
 */
public final class RecursiveDescentParsing {
    /** The input does not follow the grammar. */
    public static final class ParseError extends RuntimeException {
        private static final long serialVersionUID = 1L;

        ParseError(String message) {
            super(message);
        }
    }

    private final TracedText text;
    private final Tracer t;
    private final TracedNodes tree;
    private int pos = 0;
    private final List<TracedNode> pending = new ArrayList<>(); // the nodes of the rules still running, innermost last

    public RecursiveDescentParsing(TracedText text, Tracer t) {
        this.text = text;
        this.t = t;
        this.tree = t.nodes("parse tree", "tree");
    }

    /** The next character, or 0 at the end of the input. */
    private char peek() {
        return pos < text.size() ? text.get(pos) : '\0';
    }

    /** A new node, hung under {@code parent} after its other children. */
    private TracedNode add(TracedNode parent, String label) {
        TracedNode node = tree.create(0, label);
        if (parent != null) {
            List<TracedNode> children = parent.children();
            children.add(node);
            parent.setChildren(children);
        }
        return node;
    }

    private TracedNode open(String rule, TracedNode parent) {
        t.enter(rule, "pos", pos);
        TracedNode node = add(parent, rule);
        node.mark("active");
        pending.add(node);
        return node;
    }

    private void close(TracedNode node, int value) {
        node.note("=" + value);
        node.mark("done");
        pending.remove(pending.size() - 1);
        t.exit();
    }

    /** Consume the next character, which the caller has checked, as a leaf of the tree. */
    private char take(TracedNode parent) {
        char symbol = text.peek(pos);
        TracedNode leaf = add(parent, String.valueOf(symbol));
        leaf.mark("done");
        text.mark(pos, "done");
        pos++;
        text.pointer("pos", pos);
        return symbol;
    }

    private ParseError fail(String expected) {
        if (pos < text.size()) {
            text.mark(pos, "rejected");
        }
        t.note("Syntax error at position " + pos + ": expected " + expected);
        return new ParseError("expected " + expected + " at position " + pos);
    }

    /** The value of the whole input. Throws ParseError if it is not an expression. */
    public int parse() {
        text.pointer("pos", 0);
        int value = expr(null);
        if (pos < text.size()) {
            throw fail("an operator or the end");
        }
        return value;
    }

    /** After an error, the rules still running fail too, innermost first. */
    public void abandon() {
        while (!pending.isEmpty()) {
            pending.remove(pending.size() - 1).mark("rejected");
            t.exit();
        }
    }

    private int expr(TracedNode parent) {
        TracedNode node = open("expr", parent);
        int value = term(node);
        for (char ahead = peek(); ahead == '+' || ahead == '-'; ahead = peek()) {
            char op = take(node);
            int right = term(node);
            value = op == '+' ? value + right : value - right;
        }
        close(node, value);
        return value;
    }

    private int term(TracedNode parent) {
        TracedNode node = open("term", parent);
        int value = factor(node);
        while (peek() == '*') {
            take(node);
            value *= factor(node);
        }
        close(node, value);
        return value;
    }

    private int factor(TracedNode parent) {
        TracedNode node = open("factor", parent);
        char ahead = peek();
        int value;
        if (ahead == '(') {
            take(node);
            value = expr(node);
            if (peek() != ')') {
                throw fail(")");
            }
            take(node);
        } else if (ahead >= '0' && ahead <= '9') {
            value = take(node) - '0';
        } else {
            throw fail("a digit or (");
        }
        close(node, value);
        return value;
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Being parsed");
        t.legend("done", "Parsed");
        t.legend("rejected", "Failed");
        TracedText text = t.text("input", input.get("expression").asString());
        RecursiveDescentParsing parser = new RecursiveDescentParsing(text, t);
        int value;
        try {
            value = parser.parse();
        } catch (ParseError error) {
            parser.abandon();
            return;
        }
        t.set("value", value);
    }
}

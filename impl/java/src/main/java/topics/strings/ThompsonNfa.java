// Regular expressions by Thompson's construction: compile the expression to an NFA, then follow every path at once.
package topics.strings;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/**
 * The machine. States are numbered from 0 in the order they are made.
 *
 * <p>A character state reads its character and moves on along {@code out}. A split state reads
 * nothing and moves on along both {@code out} and {@code out1}. The accepting state has no arrow.
 */
public final class ThompsonNfa {
    private enum Kind { CHAR, CAT, ALT, STAR, PLUS, OPT }

    /** A node of the expression's syntax tree. */
    private static final class Tree {
        final Kind kind;
        final int at; // where its character or operator stands in the expression; -1 for CAT
        final Tree left;
        final Tree right;
        int state = -1; // the state made for it; CAT makes none
        final int width; // the room its states take in the drawing: columns,
        final int height; // and half rows

        Tree(Kind kind, int at, Tree left, Tree right) {
            this.kind = kind;
            this.at = at;
            this.left = left;
            this.right = right;
            if (kind == Kind.CHAR) {
                width = 1;
                height = 2;
            } else if (kind == Kind.CAT) { // side by side
                width = left.width + right.width;
                height = Math.max(left.height, right.height);
            } else if (kind == Kind.ALT) { // the split state, then one side above the other
                width = 1 + Math.max(left.width, right.width);
                height = left.height + right.height;
            } else { // a repetition: the split state under the body
                width = left.width;
                height = left.height + 2;
            }
        }
    }

    /**
     * Reads an expression made of characters, {@code |}, {@code *}, {@code +}, {@code ?} and parentheses.
     *
     * <p>alternation = sequence { "|" sequence };  sequence = repeat { repeat };
     * repeat = atom { "*" | "+" | "?" };  atom = character | "(" alternation ")".
     * The expression is taken to be well formed.
     */
    private static final class Parser {
        private final String source;
        private int pos = 0;

        Parser(String source) {
            this.source = source;
        }

        /** The next character, or 0 at the end. */
        private char peek() {
            return pos < source.length() ? source.charAt(pos) : '\0';
        }

        Tree alternation() {
            Tree tree = sequence();
            while (peek() == '|') {
                int at = pos;
                pos++;
                Tree right = sequence();
                tree = new Tree(Kind.ALT, at, tree, right);
            }
            return tree;
        }

        private Tree sequence() {
            Tree tree = repeat();
            while (peek() != '\0' && peek() != '|' && peek() != ')') {
                Tree right = repeat();
                tree = new Tree(Kind.CAT, -1, tree, right);
            }
            return tree;
        }

        private Tree repeat() {
            Tree tree = atom();
            while (peek() == '*' || peek() == '+' || peek() == '?') {
                Kind kind = peek() == '*' ? Kind.STAR : peek() == '+' ? Kind.PLUS : Kind.OPT;
                tree = new Tree(kind, pos, tree, null);
                pos++;
            }
            return tree;
        }

        private Tree atom() {
            if (peek() == '(') {
                pos++;
                Tree tree = alternation();
                pos++; // the closing parenthesis
                return tree;
            }
            Tree tree = new Tree(Kind.CHAR, pos, null, null);
            pos++;
            return tree;
        }
    }

    /** A loose arrow: which 0 is the state's arrow {@code out}; which 1 is {@code out1}. */
    private record Exit(int state, int which) {}

    /** A piece of the machine under construction: where it starts, and its arrows that lead nowhere yet. */
    private record Fragment(int start, List<Exit> exits) {}

    private final TracedText regex;
    private final TracedGraph graph;
    private final List<String> label = new ArrayList<>(); // what a state shows: its character, its operator, or "ok"
    private final List<Character> reads = new ArrayList<>(); // the character a state reads, or 0 if it reads nothing
    private final List<Integer> out = new ArrayList<>();
    private final List<Integer> out1 = new ArrayList<>();
    private final List<Integer> column = new ArrayList<>(); // where the state is drawn
    private final List<Integer> row = new ArrayList<>();
    private final int[] seen; // the last step at which each state was reached
    private final int start;
    private final int accept;

    public ThompsonNfa(TracedText regex, Tracer t) {
        this.regex = regex;
        String source = regex.toString();
        Tree tree = new Parser(source).alternation();
        Fragment whole = build(tree, source);
        accept = addState("ok", '\0', -1);
        patch(whole.exits(), accept);
        start = whole.start();

        place(tree, 0, 0);
        column.set(accept, tree.width);
        row.set(accept, tree.height / 2);
        graph = t.graph("nfa", drawing(tree.width, tree.height));
        t.note("A letter state reads its letter and moves on; an operator state moves on without reading");
        seen = new int[label.size()];
        Arrays.fill(seen, -1);
    }

    private int addState(String shown, char read, int at) {
        label.add(shown);
        reads.add(read);
        out.add(-1);
        out1.add(-1);
        column.add(0);
        row.add(0);
        if (at >= 0) {
            regex.mark(at, "done");
        }
        return label.size() - 1;
    }

    /** Point every loose arrow at the target. */
    private void patch(List<Exit> exits, int target) {
        for (Exit exit : exits) {
            if (exit.which() == 0) {
                out.set(exit.state(), target);
            } else {
                out1.set(exit.state(), target);
            }
        }
    }

    /** Thompson's construction: one case for each kind of node, working upwards from the characters. */
    private Fragment build(Tree tree, String source) {
        if (tree.kind == Kind.CHAR) {
            int state = addState(String.valueOf(source.charAt(tree.at)), source.charAt(tree.at), tree.at);
            tree.state = state;
            return new Fragment(state, List.of(new Exit(state, 0)));
        }
        Fragment left = build(tree.left, source);
        if (tree.kind == Kind.CAT) { // left, then right
            Fragment right = build(tree.right, source);
            patch(left.exits(), right.start());
            return new Fragment(left.start(), right.exits());
        }
        if (tree.kind == Kind.ALT) { // a split state chooses left or right
            Fragment right = build(tree.right, source);
            int state = addState("|", '\0', tree.at);
            tree.state = state;
            out.set(state, left.start());
            out1.set(state, right.start());
            List<Exit> exits = new ArrayList<>(left.exits());
            exits.addAll(right.exits());
            return new Fragment(state, exits);
        }
        // The three repetitions: a split state either enters the body or leaves.
        int state = addState(String.valueOf(source.charAt(tree.at)), '\0', tree.at);
        tree.state = state;
        out.set(state, left.start());
        if (tree.kind == Kind.OPT) { // the body once, or not at all
            List<Exit> exits = new ArrayList<>(left.exits());
            exits.add(new Exit(state, 1));
            return new Fragment(state, exits);
        }
        patch(left.exits(), state); // after the body, back to the choice
        if (tree.kind == Kind.STAR) { // the choice comes first: the body may be skipped
            return new Fragment(state, List.of(new Exit(state, 1)));
        }
        return new Fragment(left.start(), List.of(new Exit(state, 1))); // plus: the body comes first
    }

    /**
     * Lay the states out left to right in the order the text meets them, in a box whose corner is given.
     *
     * <p>The two sides of an alternation go above one another, and the split state of a
     * repetition goes under the body it repeats.
     */
    private void place(Tree tree, int atColumn, int atRow) {
        if (tree.kind == Kind.CHAR) {
            column.set(tree.state, atColumn);
            row.set(tree.state, atRow + 1);
        } else if (tree.kind == Kind.CAT) {
            place(tree.left, atColumn, atRow + (tree.height - tree.left.height) / 2);
            place(tree.right, atColumn + tree.left.width, atRow + (tree.height - tree.right.height) / 2);
        } else if (tree.kind == Kind.ALT) {
            column.set(tree.state, atColumn);
            row.set(tree.state, atRow + tree.height / 2);
            place(tree.left, atColumn + 1, atRow);
            place(tree.right, atColumn + 1, atRow + tree.left.height);
        } else {
            place(tree.left, atColumn, atRow);
            column.set(tree.state, tree.kind == Kind.PLUS ? atColumn + tree.width - 1 : atColumn);
            row.set(tree.state, atRow + tree.left.height + 1);
        }
    }

    /** The machine in the standard graph shape. A node's label is what the state reads, or its operator. */
    private Json drawing(int columns, int rows) {
        List<String> nodes = new ArrayList<>();
        List<String> edges = new ArrayList<>();
        for (int s = 0; s < label.size(); s++) {
            double x = 0.04 + 0.92 * column.get(s) / columns;
            double y = 0.5 + 0.4 * (2 * row.get(s) - rows) / Math.max(1, rows - 2);
            String shown = label.get(s).replace("\\", "\\\\").replace("\"", "\\\"");
            nodes.add("{\"label\": \"" + shown + "\", \"x\": " + x + ", \"y\": " + y + "}");
            if (out.get(s) >= 0) edges.add("[" + s + ", " + out.get(s) + "]");
            if (out1.get(s) >= 0) edges.add("[" + s + ", " + out1.get(s) + "]");
        }
        return Json.parse("{\"directed\": true, \"nodes\": [" + String.join(", ", nodes)
                + "], \"edges\": [" + String.join(", ", edges) + "]}");
    }

    /** Add a state to the set being gathered. A split state is passed through at once, along both arrows. */
    private void reach(int state, int step, List<Integer> reached) {
        if (seen[state] == step) return;
        seen[state] = step;
        if (out1.get(state) >= 0) { // only split states have a second arrow
            graph.inspect(state, out.get(state));
            reach(out.get(state), step, reached);
            graph.inspect(state, out1.get(state));
            reach(out1.get(state), step, reached);
            return;
        }
        reached.add(state);
        graph.markNode(state, "frontier");
    }

    /** Does the expression match the whole text? Keeps the set of states the machine could be in. */
    public boolean matches(TracedText text, Tracer t) {
        List<Integer> current = new ArrayList<>();
        reach(start, 0, current);
        for (int state : current) {
            graph.markNode(state, "active");
        }
        t.set("active", current.size());
        for (int i = 0; i < text.size(); i++) {
            text.pointer("i", i);
            char letter = text.get(i);
            List<Integer> reached = new ArrayList<>();
            for (int state : current) {
                if (reads.get(state) == letter) {
                    graph.inspect(state, out.get(state));
                    reach(out.get(state), i + 1, reached);
                }
            }
            for (int state : current) {
                if (seen[state] != i + 1) {
                    graph.markNode(state, "idle");
                }
            }
            for (int state : reached) {
                graph.markNode(state, "active");
            }
            current = reached;
            t.set("active", current.size());
            if (current.isEmpty()) {
                t.note("No state is left: no text that begins like this can match");
                return false;
            }
        }
        if (current.contains(accept)) {
            graph.markNode(accept, "done");
            t.note("The text has been read and ok is among the states: it matches");
            return true;
        }
        t.note("The text has been read and ok is not among the states: no match");
        return false;
    }

    public static void run(Json input, Tracer t) {
        TracedText regex = t.text("regex", input.get("regex").asString());
        TracedText text = t.text("text", input.get("text").asString());
        text.align(regex, 0); // one picture: the text under the expression
        ThompsonNfa nfa = new ThompsonNfa(regex, t);
        nfa.matches(text, t);
    }
}

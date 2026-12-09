// Minimax: the value of a game tree when one player maximises the score and the other minimises it.
package topics.gamesearch;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Minimax {
    private static final int INFINITY = 1_000_000; // beyond any score in a tree

    /** A position in the game: a leaf with a score, or a choice between moves. */
    public static final class Position {
        final TracedNode view; // the node on screen; it holds the position's value once that is known
        final List<Position> moves = new ArrayList<>(); // the positions one move away, in input order
        int best = -1; // the move the player whose turn it is should choose

        Position(TracedNode view) {
            this.view = view;
        }
    }

    /** The value of a game tree and the moves that lead to it. */
    public record Result(int value, List<Integer> line) {}

    private final Tracer t;
    private int leaves; // how many leaf scores have been looked at

    public Minimax(Tracer t) {
        this.t = t;
    }

    /** Draw the positions described by nested lists `depth` levels deep, under `parent` if there is one. */
    public static Position build(Json tree, int depth, boolean maximizing, TracedNodes nodes, Position parent) {
        boolean leaf = depth == 0;
        Position position = new Position(nodes.create(leaf ? tree.asInt() : 0));
        if (parent != null) {
            parent.view.setChild(String.valueOf(parent.moves.size()), position.view);
            parent.moves.add(position);
        }
        if (!leaf) {
            position.view.note(maximizing ? "max" : "min");
            for (Json subtree : tree.asList()) {
                build(subtree, depth - 1, !maximizing, nodes, position);
            }
        }
        return position;
    }

    /** The score the game ends with from here if both players always choose their best move. */
    public int value(Position position, boolean maximizing) {
        t.enter("minimax", "turn", maximizing ? "max" : "min");
        position.view.mark("active");
        int value;
        if (position.moves.isEmpty()) {
            value = position.view.value(); // the game ends here, or the look-ahead does: the score is given
            leaves++;
            t.set("leaves evaluated", leaves);
        } else {
            value = maximizing ? -INFINITY : INFINITY;
            for (int k = 0; k < position.moves.size(); k++) {
                int reply = value(position.moves.get(k), !maximizing);
                if (maximizing ? reply > value : reply < value) {
                    value = reply;
                    position.best = k;
                }
            }
            position.view.setValue(value);
        }
        position.view.mark("visited");
        t.exit();
        return value;
    }

    /** The moves both players choose from the root on, marked as the answer. */
    public static List<Integer> bestLine(Position root) {
        List<Integer> line = new ArrayList<>();
        Position position = root;
        position.view.mark("path");
        while (!position.moves.isEmpty()) {
            line.add(position.best);
            position = position.moves.get(position.best);
            position.view.mark("path");
        }
        return line;
    }

    /** Evaluate a game tree with Max to move at the root. Returns its value and the best line of play. */
    public static Result solve(Json tree, int depth, Tracer t) {
        TracedNodes nodes = t.nodes("tree", "tree");
        Position root = build(tree, depth, true, nodes, null);
        int value = new Minimax(t).value(root, true);
        List<Integer> line = bestLine(root);
        t.note("Max should play move " + (line.get(0) + 1) + ": with best play on both sides the game ends at " + value);
        return new Result(value, line);
    }

    public static void run(Json input, Tracer t) {
        solve(input.get("tree"), input.get("depth").asInt(), t);
    }
}

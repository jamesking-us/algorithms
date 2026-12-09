// Alpha-beta pruning: minimax that stops looking at a position once it cannot change the answer.
package topics.gamesearch;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class AlphaBetaPruning {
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

    /** The value of a game tree, the moves that lead to it, and how many leaves had to be looked at. */
    public record Result(int value, List<Integer> line, int leaves) {}

    private final Tracer t;
    private int leaves; // how many leaf scores have been looked at

    public AlphaBetaPruning(Tracer t) {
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

    private static int countLeaves(Position position) {
        if (position.moves.isEmpty()) {
            return 1;
        }
        int total = 0;
        for (Position move : position.moves) {
            total += countLeaves(move);
        }
        return total;
    }

    /** A bound as text. The infinities stand for "no bound yet". */
    private static String bound(int value) {
        if (value >= INFINITY) {
            return "+∞";
        }
        if (value <= -INFINITY) {
            return "-∞";
        }
        return String.valueOf(value);
    }

    private static String window(int alpha, int beta) {
        return "α=" + bound(alpha) + " β=" + bound(beta);
    }

    /** Rule out a position and everything below it: none of it will be looked at. */
    private static void prune(Position position) {
        position.view.mark("rejected");
        for (Position move : position.moves) {
            prune(move);
        }
    }

    /**
     * The minimax value of a position, exact whenever it lies strictly between alpha and beta.
     *
     * <p>Alpha is the score Max can already be sure of from the moves tried on the way down, and
     * beta the score Min can be sure of. Outside that window only a bound is returned.
     */
    public int value(Position position, boolean maximizing, int alpha, int beta) {
        t.enter("alphabeta", "turn", maximizing ? "max" : "min", "alpha", bound(alpha), "beta", bound(beta));
        position.view.mark("active");
        if (position.moves.isEmpty()) {
            int score = position.view.value(); // the game ends here, or the look-ahead does: the score is given
            leaves++;
            t.set("leaves evaluated", leaves);
            position.view.mark("visited");
            t.exit();
            return score;
        }

        int low = alpha; // the window on arrival
        int high = beta;
        position.view.note(window(alpha, beta));
        int value = maximizing ? -INFINITY : INFINITY;
        for (int k = 0; k < position.moves.size(); k++) {
            int reply = value(position.moves.get(k), !maximizing, alpha, beta);
            if (maximizing ? reply > value : reply < value) {
                value = reply;
                position.best = k;
                position.view.setValue(value);
            }
            if (maximizing && value > alpha) {
                alpha = value;
                position.view.note(window(alpha, beta));
            }
            if (!maximizing && value < beta) {
                beta = value;
                position.view.note(window(alpha, beta));
            }
            if (alpha >= beta) {
                if (k + 1 < position.moves.size()) {
                    String other = maximizing ? "Min" : "Max";
                    t.note("beta " + bound(beta) + " ≤ alpha " + bound(alpha) + ": " + other
                            + " already has a choice at least as good higher up and will not let play come here. "
                            + "The moves not yet tried are pruned");
                    for (int rest = k + 1; rest < position.moves.size(); rest++) {
                        prune(position.moves.get(rest));
                    }
                }
                break;
            }
        }

        // Inside the window the value is exact; at or beyond an edge it is only a bound.
        if (value <= low) {
            position.view.note("≤" + value);
        } else if (value >= high) {
            position.view.note("≥" + value);
        } else {
            position.view.note("");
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

    /** Evaluate a game tree with Max to move at the root. */
    public static Result solve(Json tree, int depth, Tracer t) {
        TracedNodes nodes = t.nodes("tree", "tree");
        Position root = build(tree, depth, true, nodes, null);
        AlphaBetaPruning search = new AlphaBetaPruning(t);
        int value = search.value(root, true, -INFINITY, INFINITY);
        List<Integer> line = bestLine(root);
        int total = countLeaves(root);
        t.note("Max should play move " + (line.get(0) + 1) + " for a score of " + value + ". Alpha-beta looked at "
                + search.leaves + " of the " + total + " leaves; minimax looks at all " + total
                + " and gives the same answer");
        return new Result(value, line, search.leaves);
    }

    public static void run(Json input, Tracer t) {
        solve(input.get("tree"), input.get("depth").asInt(), t);
    }
}

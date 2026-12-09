// Negamax with iterative deepening: alpha-beta search written once for both players, run deeper and deeper.
package topics.gamesearch;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Negamax {
    private static final int INFINITY = 1_000_000; // beyond any score in a tree

    /**
     * A position in the game. `score` is from Max's point of view: the final score where the game
     * ends, and elsewhere an estimate, used when the search has to stop there.
     */
    public static final class Position {
        final TracedNode view; // the node on screen; it holds the position's value for the player to move
        final int score;
        final boolean maxToMove;
        final List<Position> moves = new ArrayList<>(); // the positions one move away, in input order
        List<Integer> order = new ArrayList<>(); // the order in which to try the moves: the best of the last pass first
        int best = -1; // the move found best by the last search of this position
        boolean touched; // whether the last pass changed the node on screen

        Position(TracedNode view, int score, boolean maxToMove) {
            this.view = view;
            this.score = score;
            this.maxToMove = maxToMove;
        }
    }

    /** The value, the best line, and the positions the deepest pass looked at with and without move ordering. */
    public record Result(int value, List<Integer> line, int cost, int plain) {}

    private final Tracer t;
    int searched; // positions looked at, over all passes

    public Negamax(Tracer t) {
        this.t = t;
    }

    /** Draw a position and everything below it. A node shows its value once searched, and 0 until then. */
    public static Position build(Json spec, boolean maxToMove, TracedNodes nodes, Position parent) {
        List<Json> moves = spec.get("moves").asList();
        boolean leaf = moves.isEmpty();
        int score = spec.get("score").asInt();
        Position position = new Position(nodes.create(leaf ? score : 0), score, maxToMove);
        if (parent != null) {
            parent.view.setChild(String.valueOf(parent.moves.size()), position.view);
            parent.moves.add(position);
        }
        position.view.note(maxToMove ? "Max" : "Min");
        for (int k = 0; k < moves.size(); k++) {
            build(moves.get(k), !maxToMove, nodes, position);
            position.order.add(k);
        }
        return position;
    }

    private static String bound(int value) {
        if (value >= INFINITY) {
            return "+∞";
        }
        if (value <= -INFINITY) {
            return "-∞";
        }
        return String.valueOf(value);
    }

    /**
     * The value of a position for the player to move, looking `depth` moves ahead.
     *
     * <p>Both players maximise their own value, and one player's gain is the other's loss, so a
     * move is worth to the mover the negative of what the position after it is worth to the
     * opponent. As in alpha-beta, the result is exact when it lies strictly between alpha and beta.
     */
    public int value(Position position, int depth, int alpha, int beta) {
        t.enter("negamax", "depth", depth, "alpha", bound(alpha), "beta", bound(beta));
        position.view.mark("active");
        position.touched = true;
        searched++;
        int sign = position.maxToMove ? 1 : -1;
        if (position.moves.isEmpty() || depth == 0) {
            int value = sign * position.score; // the game is over, or the look-ahead is: use the score or the estimate
            position.view.setValue(value);
            position.view.mark(position.moves.isEmpty() ? "visited" : "frontier");
            t.exit();
            return value;
        }

        int value = -INFINITY;
        for (int tried = 0; tried < position.order.size(); tried++) {
            int k = position.order.get(tried);
            int reply = -value(position.moves.get(k), depth - 1, -beta, -alpha);
            if (reply > value) {
                value = reply;
                position.best = k;
                position.view.setValue(value);
            }
            alpha = Math.max(alpha, value);
            if (alpha >= beta) {
                if (tried + 1 < position.order.size()) {
                    t.note(bound(value) + " ≥ beta " + bound(beta)
                            + ": the opponent will not allow this. The other moves are pruned");
                    for (int rest = tried + 1; rest < position.order.size(); rest++) {
                        prune(position.moves.get(position.order.get(rest)));
                    }
                }
                break;
            }
        }
        // Next time, try the best move first and the others in the order they had.
        List<Integer> order = new ArrayList<>();
        order.add(position.best);
        for (int k : position.order) {
            if (k != position.best) {
                order.add(k);
            }
        }
        position.order = order;
        position.view.mark("visited");
        t.exit();
        return value;
    }

    /** Rule out a position and everything below it in this pass. */
    private static void prune(Position position) {
        position.view.mark("rejected");
        position.touched = true;
        for (Position move : position.moves) {
            prune(move);
        }
    }

    /** Clear what the last pass left on screen. */
    private static void reset(Position position) {
        if (position.touched) {
            position.view.mark("idle");
            if (!position.moves.isEmpty()) {
                position.view.setValue(0);
            } else {
                position.view.setValue(position.score);
            }
            position.touched = false;
        }
        for (Position move : position.moves) {
            reset(move);
        }
    }

    /** Forget what earlier passes learned about the order of moves. */
    private static void unordered(Position position) {
        position.order = new ArrayList<>();
        for (int k = 0; k < position.moves.size(); k++) {
            position.order.add(k);
        }
        for (Position move : position.moves) {
            unordered(move);
        }
    }

    /** The moves both players choose from the root on, as far as the last pass looked, marked as the answer. */
    public static List<Integer> bestLine(Position root, int depth) {
        List<Integer> line = new ArrayList<>();
        Position position = root;
        position.view.mark("path");
        while (!position.moves.isEmpty() && line.size() < depth) {
            line.add(position.best);
            position = position.moves.get(position.best);
            position.view.mark("path");
        }
        return line;
    }

    /**
     * Search to depth 1, then 2, and so on to `maxDepth`. Each pass tries first the moves the last one found best.
     * Returns the value of the root for Max and the number of positions the last pass looked at.
     */
    private static int[] iterativeDeepening(Position root, int maxDepth, TracedGrid passes, Tracer t) {
        Negamax search = new Negamax(t);
        int value = 0;
        int cost = 0;
        for (int depth = 1; depth <= maxDepth; depth++) {
            if (depth > 1) {
                reset(root);
                t.note("Search again, one move deeper. Every position tries the best move of the last pass first");
            }
            t.set("depth limit", depth);
            int before = search.searched;
            value = search.value(root, depth, -INFINITY, INFINITY);
            cost = search.searched - before;
            passes.set(depth - 1, 0, value);
            passes.set(depth - 1, 1, root.best + 1);
            passes.set(depth - 1, 2, cost);
        }
        return new int[] {value, cost};
    }

    /** Search a game tree with Max to move at the root. */
    public static Result solve(Json tree, int maxDepth, Tracer t) {
        TracedNodes nodes = t.nodes("tree", "tree");
        Position root = build(tree, true, nodes, null);
        List<String> labels = new ArrayList<>();
        for (int d = 1; d <= maxDepth; d++) {
            labels.add("depth " + d);
        }
        TracedGrid passes = t.table("passes", labels, List.of("value", "move", "positions"));
        int[] outcome = iterativeDeepening(root, maxDepth, passes, t);
        int value = outcome[0];
        int cost = outcome[1];
        List<Integer> line = bestLine(root, maxDepth);

        // The deepest pass once more, with every move list in input order, not recorded: what the ordering saved.
        t.pause();
        unordered(root);
        Negamax plain = new Negamax(t);
        plain.value(root, maxDepth, -INFINITY, INFINITY);
        t.resume();
        t.note("Max plays move " + (line.get(0) + 1) + " for " + value);
        if (cost <= plain.searched) {
            t.note("With the best moves of the earlier passes first, the depth " + maxDepth + " pass looked at " + cost
                    + " positions; with the moves in input order it would have looked at " + plain.searched);
        } else {
            t.note("The depth " + maxDepth + " pass looked at " + cost + " positions, more than the " + plain.searched
                    + " it would have needed with the moves in input order: the shallower passes put a bad move first");
        }
        return new Result(value, line, cost, plain.searched);
    }

    public static void run(Json input, Tracer t) {
        solve(input.get("tree"), input.get("depth").asInt(), t);
    }
}

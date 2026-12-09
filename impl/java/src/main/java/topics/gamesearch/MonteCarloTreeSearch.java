// Monte Carlo tree search: choose a move by growing a tree of the moves tried so far, guided by random games.
package topics.gamesearch;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/** Search for the best first move in Nim: take 1 to maxTake stones, whoever takes the last one wins. */
public final class MonteCarloTreeSearch {
    private static final String[] PLAYERS = {"A", "B"}; // A moves first

    /** A node of the search tree: a pile of stones, and how the games played through it went. */
    public static final class Position {
        final TracedNode view;
        final int stones;
        final int mover; // who made the move that led here: 0 for A, 1 for B
        final Position parent;
        final List<Position> children = new ArrayList<>(); // children[k] is the position after taking k + 1 stones
        int visits; // the games that passed through this position
        int wins; // those of them that `mover` won

        Position(TracedNode view, int stones, int mover, Position parent) {
            this.view = view;
            this.stones = stones;
            this.mover = mover;
            this.parent = parent;
        }
    }

    private final int maxTake;
    private final double exploration;
    private final Prng prng;
    private final Tracer t;
    private final TracedNodes tree;
    private final Position root;

    public MonteCarloTreeSearch(int stones, int maxTake, double exploration, Prng prng, Tracer t) {
        this.maxTake = maxTake;
        this.exploration = exploration;
        this.prng = prng;
        this.t = t;
        tree = t.nodes("tree", "tree");
        root = new Position(tree.create(stones), stones, 1, null); // as if B had just moved: A is to move
        root.view.note("0/0");
    }

    /** Newton's method for a fixed number of steps: only + - * and /, so every language gets the same digits. */
    private static double squareRoot(double x) {
        if (x <= 0.0) {
            return 0.0;
        }
        double root = x > 1.0 ? x : 1.0;
        for (int step = 0; step < 24; step++) {
            root = 0.5 * (root + x / root);
        }
        return root;
    }

    /** UCB1: how well the move has done so far, plus a bonus that is large while it has been tried little. */
    private double score(Position child) {
        double won = (double) child.wins / child.visits;
        double bonus = squareRoot(Fmath.log(child.parent.visits) / child.visits);
        return won + exploration * bonus;
    }

    /** Walk down from the root by the best score until a position that still has a move to try, or the end. */
    private Position select() {
        Position position = root;
        int stones = position.view.value();
        while (stones > 0 && position.children.size() == Math.min(maxTake, stones)) {
            int moves = position.children.size();
            Position best = position.children.get(0);
            double bestScore = 0.0;
            for (int take = 1; take <= moves; take++) {
                Position child = position.children.get(take - 1);
                double childScore = score(child);
                t.set("score of taking " + take, childScore);
                if (take == 1 || childScore > bestScore) {
                    best = child;
                    bestScore = childScore;
                }
            }
            position = best;
            stones = position.view.value();
            for (int take = 1; take <= moves; take++) {
                t.set("score of taking " + take, null);
            }
        }
        return position;
    }

    /** Add the position after the first move not tried yet. */
    private Position expand(Position position) {
        int take = position.children.size() + 1;
        int stones = position.stones - take;
        Position child = new Position(tree.create(stones), stones, 1 - position.mover, position);
        position.children.add(child);
        position.view.setChild(String.valueOf(take), child.view);
        return child;
    }

    /** Finish the game from a position with random moves. Returns the winner: 0 for A, 1 for B. */
    private int playout(Position position) {
        int stones = position.stones;
        int player = position.mover;
        if (stones == 0) {
            t.note("The game is over here: " + PLAYERS[player] + " took the last stone and wins");
            return player;
        }
        StringBuilder story = new StringBuilder("A random game from here (" + stones + " left):");
        while (stones > 0) {
            player = 1 - player;
            int take = 1 + prng.nextInt(Math.min(maxTake, stones));
            stones -= take;
            story.append(" ").append(PLAYERS[player]).append(" takes ").append(take);
            story.append(stones > 0 ? "," : " and wins");
        }
        t.note(story.toString());
        return player;
    }

    /** Count the game in every position from the new one back up to the root. */
    private static void backUp(Position position, int winner) {
        while (position != null) {
            position.visits++;
            if (position.mover == winner) {
                position.wins++;
            }
            position.view.note(position.wins + "/" + position.visits);
            position = position.parent;
        }
    }

    /**
     * Run the four steps {@code iterations} times. Returns how many stones the most visited first move takes.
     *
     * <p>The first {@code shown} iterations are recorded in full. After that the walk down the tree and
     * the random game are not recorded, only the new node and the counts that change.
     */
    public int search(int iterations, int shown) {
        for (int iteration = 1; iteration <= iterations; iteration++) {
            t.set("iteration", iteration);
            if (iteration > shown) {
                t.pause();
            }
            Position leaf = select();
            t.resume(); // a node must never be added unseen
            if (leaf.stones > 0) {
                leaf = expand(leaf);
            }
            if (iteration > shown) {
                t.pause();
            }
            int winner = playout(leaf);
            t.resume();
            backUp(leaf, winner);
            if (iteration == shown && iteration < iterations) {
                t.note("Later iterations repeat these four steps. "
                        + "From here on only the new node and the counts that change are shown");
            }
        }

        Position best = root.children.get(0);
        for (Position child : root.children) {
            if (child.visits > best.visits) {
                best = child;
            }
        }
        int take = root.stones - best.stones;
        root.view.mark("path");
        best.view.mark("path");
        t.note("The search chooses to take " + take + ": " + best.visits + " of the " + iterations
                + " games started with that move, and A won " + best.wins + " of them");
        return take;
    }

    public static void run(Json input, Tracer t) {
        MonteCarloTreeSearch search = new MonteCarloTreeSearch(input.get("stones").asInt(),
                input.get("max_take").asInt(), input.get("exploration").asDouble(),
                new Prng(input.get("seed").asLong()), t);
        search.search(input.get("iterations").asInt(), input.get("shown").asInt());
    }
}

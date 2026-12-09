// Expectimax: the value of a game tree in which some moves are made by chance, not by an opponent.
package topics.gamesearch;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class Expectimax {
    private static final double INFINITY = 1_000_000.0; // beyond any score in a tree

    /**
     * The positions of a game tree, numbered in the order they are drawn: each parent before its children.
     *
     * <p>`levels` says who moves at each depth: "max", "min" or "chance". Below the last level are the
     * leaves, which hold the scores the game can end with.
     */
    public static final class GameTree {
        final List<String> kind = new ArrayList<>(); // who moves at each position; "leaf" where the game ends
        final List<Integer> score = new ArrayList<>(); // the score at each leaf (0 elsewhere)
        final List<List<Integer>> moves = new ArrayList<>(); // the positions one move away, in input order
        private final List<String> levels;
        private final List<Double> x = new ArrayList<>(); // where each position is drawn
        private final List<Double> y = new ArrayList<>();
        private int leaves;

        GameTree(Json tree, List<String> levels) {
            this.levels = levels;
            add(tree, 0);
        }

        private int add(Json tree, int depth) {
            int position = kind.size();
            int last = levels.size();
            kind.add(depth == last ? "leaf" : levels.get(depth));
            score.add(depth == last ? tree.asInt() : 0);
            moves.add(new ArrayList<>());
            x.add(0.0);
            y.add(0.08 + 0.84 * depth / last);
            if (depth == last) {
                x.set(position, (double) leaves); // leaves side by side; rescaled once all are counted
                leaves++;
                return position;
            }
            for (Json subtree : tree.asList()) {
                int move = add(subtree, depth + 1);
                moves.get(position).add(move);
            }
            // A parent sits midway over its first and last child.
            List<Integer> mine = moves.get(position);
            x.set(position, (x.get(mine.get(0)) + x.get(mine.get(mine.size() - 1))) / 2.0);
            return position;
        }

        /** The tree in the standard graph shape. Leaves are labelled with their scores, the others with who moves. */
        Json drawing() {
            List<String> nodes = new ArrayList<>();
            List<String> edges = new ArrayList<>();
            for (int position = 0; position < kind.size(); position++) {
                double at = 0.05 + 0.9 * (x.get(position) + 0.5) / leaves;
                String label = kind.get(position).equals("leaf") ? String.valueOf(score.get(position)) : kind.get(position);
                nodes.add("{\"label\": \"" + label + "\", \"x\": " + at + ", \"y\": " + y.get(position) + "}");
                for (int move : moves.get(position)) {
                    edges.add("[" + position + ", " + move + "]");
                }
            }
            return Json.parse("{\"directed\": true, \"nodes\": [" + String.join(", ", nodes)
                    + "], \"edges\": [" + String.join(", ", edges) + "]}");
        }
    }

    /** The expectimax value and move, then the minimax value and move. */
    public record Result(double expected, int choice, double sure, int cautious) {}

    /** A value rounded to two decimals, without trailing zeros: 5.5, 4.33, 6. */
    static String shown(double value) {
        int hundredths = value < 0 ? (int) (-value * 100.0 + 0.5) : (int) (value * 100.0 + 0.5);
        String sign = value < 0 && hundredths > 0 ? "-" : "";
        int whole = hundredths / 100;
        int rest = hundredths % 100;
        if (rest == 0) {
            return sign + whole;
        }
        if (rest % 10 == 0) {
            return sign + whole + "." + rest / 10;
        }
        return sign + whole + "." + rest / 10 + rest % 10;
    }

    private final GameTree game;
    private final TracedGraph graph;
    private final TracedGrid table; // the value of each move at the root, filled in as it is found
    final int[] best; // the move chosen at each max or min position

    Expectimax(GameTree game, TracedGraph graph, TracedGrid table) {
        this.game = game;
        this.graph = graph;
        this.table = table;
        best = new int[game.kind.size()];
        Arrays.fill(best, -1);
    }

    /** The score expected from here when Max and Min choose their best moves and chance moves are fair dice. */
    double value(int position) {
        graph.markNode(position, "active");
        String kind = game.kind.get(position);
        double value;
        if (kind.equals("leaf")) {
            value = game.score.get(position);
        } else if (kind.equals("chance")) {
            double total = 0.0;
            for (int outcome : graph.neighbors(position)) {
                total += value(outcome);
            }
            // Every outcome is equally likely, so the expected score is the average.
            value = total / game.moves.get(position).size();
        } else {
            value = kind.equals("max") ? -INFINITY : INFINITY;
            int k = 0;
            for (int move : graph.neighbors(position)) {
                double reply = value(move);
                if (position == 0) {
                    table.setReal(k, 0, reply);
                }
                if (kind.equals("max") ? reply > value : reply < value) {
                    value = reply;
                    best[position] = k;
                }
                k++;
            }
        }
        if (!kind.equals("leaf")) {
            graph.setValue(position, value);
        }
        graph.markNode(position, "visited");
        return value;
    }

    /** Minimax on the same tree: every chance move is assumed to go as badly for Max as it can. */
    static double worstCase(GameTree game, int position) {
        String kind = game.kind.get(position);
        if (kind.equals("leaf")) {
            return game.score.get(position);
        }
        double value = !kind.equals("max") ? INFINITY : -INFINITY;
        for (int move : game.moves.get(position)) {
            double reply = worstCase(game, move);
            if (kind.equals("max") ? reply > value : reply < value) {
                value = reply;
            }
        }
        return value;
    }

    private static String chanceLabel(int outcomes) {
        return "1/" + outcomes;
    }

    /** Evaluate the tree with Max to move at the root, by expectimax and, for comparison, by minimax. */
    public static Result solve(Json tree, List<String> levels, Tracer t) {
        GameTree game = new GameTree(tree, levels);
        TracedGraph graph = t.graph("tree", game.drawing());
        for (int position = 0; position < game.kind.size(); position++) {
            if (game.kind.get(position).equals("chance")) {
                for (int outcome : game.moves.get(position)) {
                    graph.labelEdge(position, outcome, chanceLabel(game.moves.get(position).size()));
                }
            }
        }
        List<Integer> rootMoves = game.moves.get(0);
        List<String> labels = new ArrayList<>();
        for (int k = 0; k < rootMoves.size(); k++) {
            labels.add("move " + (k + 1));
        }
        TracedGrid table = t.table("root moves", labels, List.of("expectimax", "minimax"));

        Expectimax search = new Expectimax(game, graph, table);
        double expected = search.value(0);
        int choice = search.best[0];

        // The same tree under minimax: the chance outcomes are treated as an opponent's choices.
        int cautious = 0;
        double sure = -INFINITY;
        for (int k = 0; k < rootMoves.size(); k++) {
            double guaranteed = worstCase(game, rootMoves.get(k));
            table.setReal(k, 1, guaranteed);
            if (guaranteed > sure) {
                sure = guaranteed;
                cautious = k;
            }
        }

        table.mark(choice, 0, "path");
        table.mark(cautious, 1, "path");
        graph.markNode(0, "path");
        graph.markEdge(0, rootMoves.get(choice), "path");
        graph.markNode(rootMoves.get(choice), "path");
        if (choice == cautious) {
            t.note("Both agree on move " + (choice + 1) + ": it has the best average, " + shown(expected)
                    + ", and the best guaranteed score, " + shown(sure));
        } else {
            t.note("Expectimax plays move " + (choice + 1) + " for an average of " + shown(expected)
                    + ". Minimax, which expects the worst from every roll, would play move " + (cautious + 1)
                    + " for a sure " + shown(sure));
        }
        return new Result(expected, choice, sure, cautious);
    }

    public static void run(Json input, Tracer t) {
        List<String> levels = new ArrayList<>();
        for (Json level : input.get("levels").asList()) {
            levels.add(level.asString());
        }
        solve(input.get("tree"), levels, t);
    }
}

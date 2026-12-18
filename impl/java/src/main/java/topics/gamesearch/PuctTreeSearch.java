// Tree search with a policy prior (PUCT): Monte Carlo tree search in which every move comes with a prior
// probability, and the rule that picks which move to look at next weighs that prior against what the search
// has found so far. The priors here are given in the input; in a real system a policy network supplies them.
package topics.gamesearch;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class PuctTreeSearch {
    private PuctTreeSearch() {}

    /**
     * Newton's method, written out so that every language computes the same digits: start above the root
     * and step down until the steps stop getting smaller.
     */
    public static double squareRoot(double x) {
        if (x <= 0.0) {
            return 0.0;
        }
        double root = x > 1.0 ? x : 1.0;
        while (true) {
            double closer = 0.5 * (root + x / root);
            if (closer >= root) {
                return root;
            }
            root = closer;
        }
    }

    /** A number between 0 and 1 to two decimal places. */
    private static String twoPlaces(double value) {
        int hundredths = (int) (value * 100.0 + 0.5);
        return hundredths / 100 + "." + hundredths / 10 % 10 + hundredths % 10;
    }

    /** The best score reachable from a node, and the moves that reach it. */
    public record Line(double score, List<Integer> moves) {}

    /**
     * A puzzle as a tree of moves. Node 0 is the start. Every other node is the position after one more
     * move and carries the prior probability of that move; a node with no moves is a finished line and
     * carries its score, between 0 and 1.
     */
    public static final class Puzzle {
        final int[] parent;
        final String[] name;
        final double[] prior;
        final double[] score;
        final List<List<Integer>> moves = new ArrayList<>();

        public Puzzle(Json nodes) {
            int count = nodes.size();
            parent = new int[count];
            name = new String[count];
            prior = new double[count];
            score = new double[count];
            for (int node = 0; node < count; node++) {
                Json given = nodes.get(node);
                parent[node] = given.get("parent").asInt();
                name[node] = given.get("move").asString();
                prior[node] = given.get("prior").asDouble();
                score[node] = given.get("score").asDouble();
                moves.add(new ArrayList<>());
            }
            for (int node = 1; node < count; node++) {
                moves.get(parent[node]).add(node);
            }
        }

        /** The best score reachable from a node and the moves that reach it, by trying every line. */
        public Line bestLine(int node) {
            if (moves.get(node).isEmpty()) {
                return new Line(score[node], List.of());
            }
            double bestScore = -1.0;
            List<Integer> best = List.of();
            for (int move : moves.get(node)) {
                Line line = bestLine(move);
                if (line.score() > bestScore) {
                    bestScore = line.score();
                    best = new ArrayList<>();
                    best.add(move);
                    best.addAll(line.moves());
                }
            }
            return new Line(bestScore, best);
        }
    }

    /**
     * The search tree: for every position reached so far, how often it was visited and what the
     * simulations through it scored in total.
     */
    public static final class PuctSearch {
        private final Puzzle puzzle;
        private final double exploration;
        private final Prng prng;
        private final Tracer t;
        final int[] visits;
        private final double[] total;
        private final boolean[] expanded;
        private final boolean[] changed; // visited since its note was last written
        private final TracedNodes tree;
        final TracedNode[] view;

        public PuctSearch(Puzzle puzzle, double exploration, Prng prng, Tracer t) {
            this.puzzle = puzzle;
            this.exploration = exploration;
            this.prng = prng;
            this.t = t;
            int count = puzzle.parent.length;
            visits = new int[count];
            total = new double[count];
            expanded = new boolean[count];
            changed = new boolean[count];
            tree = t.nodes("tree", "tree");
            view = new TracedNode[count];
            view[0] = tree.create(0, "start");
        }

        /** The average score of the simulations through a node; 0 for a node not visited yet. */
        public double mean(int node) {
            return visits[node] > 0 ? total[node] / visits[node] : 0.0;
        }

        /**
         * What the search knows about a move plus what it is still owed: the mean so far, and a bonus that
         * is proportional to the prior and shrinks each time the move is visited.
         */
        public double puct(int node) {
            int parent = puzzle.parent[node];
            double bonus = puzzle.prior[node] * squareRoot(visits[parent]) / (1 + visits[node]);
            return mean(node) + exploration * bonus;
        }

        /**
         * Walk down from the start by the highest PUCT score until a position not expanded yet, or a
         * finished line. Returns the positions passed through.
         */
        private List<Integer> select() {
            int node = 0;
            List<Integer> path = new ArrayList<>();
            path.add(0);
            while (expanded[node] && !puzzle.moves.get(node).isEmpty()) {
                List<Integer> moves = puzzle.moves.get(node);
                int best = moves.get(0);
                double bestScore = 0.0;
                for (int move : moves) {
                    double score = puct(move);
                    t.set("PUCT of " + puzzle.name[move], (int) (score * 100.0 + 0.5) / 100.0);
                    if (move == moves.get(0) || score > bestScore) {
                        best = move;
                        bestScore = score;
                    }
                }
                for (int move : moves) {
                    t.set("PUCT of " + puzzle.name[move], null);
                }
                node = best;
                view[node].mark("active");
                path.add(node);
            }
            return path;
        }

        /** Add a child for every move from the position, each labelled with its prior. */
        private void expand(int node) {
            List<Integer> moves = puzzle.moves.get(node);
            for (int k = 0; k < moves.size(); k++) {
                int move = moves.get(k);
                String label = puzzle.name[move] + " " + (int) (puzzle.prior[move] * 100.0 + 0.5) + "%";
                view[move] = tree.create(0, label);
                view[node].setChild(String.valueOf(k), view[move]);
            }
            expanded[node] = true;
        }

        /** Finish the line from a position with random moves and return its score. */
        private double playout(int node) {
            if (puzzle.moves.get(node).isEmpty()) {
                t.note(puzzle.name[node] + " is a finished line: it scores " + twoPlaces(puzzle.score[node]));
                return puzzle.score[node];
            }
            StringBuilder story = new StringBuilder("A random playout from " + puzzle.name[node] + ":");
            while (!puzzle.moves.get(node).isEmpty()) {
                List<Integer> moves = puzzle.moves.get(node);
                node = moves.get(prng.nextInt(moves.size()));
                story.append(' ').append(puzzle.name[node]);
            }
            t.note(story + ", which scores " + twoPlaces(puzzle.score[node]));
            return puzzle.score[node];
        }

        /** Count the simulation, and add its score, in every position on the way down. */
        private void backUp(List<Integer> path, double value) {
            for (int node : path) {
                visits[node]++;
                total[node] += value;
                changed[node] = true;
            }
        }

        /**
         * Write visits and mean score beside every node that has been visited since the last time.
         * A finished line scores the same every time, so only its visits are written.
         */
        private void writeNotes() {
            for (int node = 0; node < visits.length; node++) {
                if (changed[node]) {
                    changed[node] = false;
                    if (!puzzle.moves.get(node).isEmpty()) {
                        view[node].note(visits[node] + "x " + twoPlaces(mean(node)));
                    } else {
                        view[node].note(visits[node] + "x");
                    }
                }
            }
        }

        /**
         * Run the simulations and return the first move visited most. The first `shown` are recorded in
         * full; after that only new nodes are, and the counts are brought up to date every `reportEvery`.
         */
        public int search(int simulations, int shown, int reportEvery) {
            for (int simulation = 1; simulation <= simulations; simulation++) {
                boolean reported = simulation <= shown || simulation % reportEvery == 0 || simulation == simulations;
                if (reported) {
                    t.set("simulation", simulation);
                }
                if (simulation > shown) {
                    t.pause();
                }
                List<Integer> path = select();
                int leaf = path.get(path.size() - 1);
                t.resume(); // a node must never be added unseen
                if (!puzzle.moves.get(leaf).isEmpty() && !expanded[leaf]) {
                    expand(leaf);
                }
                if (simulation > shown) {
                    t.pause();
                }
                double value = playout(leaf);
                t.resume();
                backUp(path, value);
                if (simulation <= shown) {
                    for (int node : path) {
                        if (node != 0) {
                            view[node].mark("idle");
                        }
                    }
                }
                if (reported) {
                    writeNotes();
                }
                if (simulation == shown && simulation < simulations) {
                    t.note("Later simulations repeat these steps. From here on only new nodes are shown as they "
                            + "appear, and the counts are brought up to date every " + reportEvery + " simulations");
                }
            }
            List<Integer> first = puzzle.moves.get(0);
            int chosen = first.get(0);
            for (int move : first) {
                if (visits[move] > visits[chosen]) {
                    chosen = move;
                }
            }
            return chosen;
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "The path of this simulation");
        t.legend("path", "Chosen move");
        t.legend("target", "Best line");
        Puzzle puzzle = new Puzzle(input.get("nodes"));
        PuctSearch search = new PuctSearch(puzzle, input.get("exploration").asDouble(),
                new Prng(input.get("seed").asLong()), t);
        int simulations = input.get("simulations").asInt();
        int chosen = search.search(simulations, input.get("shown").asInt(), input.get("report_every").asInt());
        search.view[chosen].mark("path");
        Line line = puzzle.bestLine(0);
        List<String> names = new ArrayList<>();
        for (int node : line.moves()) {
            if (search.view[node] != null && node != chosen) {
                search.view[node].mark("target");
            }
            names.add(puzzle.name[node]);
        }
        String verdict = line.moves().get(0) == chosen
                ? "The search found its first move"
                : "The search chose a different first move";
        t.note("The search chooses " + puzzle.name[chosen] + ", visited " + search.visits[chosen] + " times in "
                + simulations + " simulations. Trying every line shows the best is " + String.join(" ", names)
                + ", which scores " + twoPlaces(line.score()) + ". " + verdict);
    }
}

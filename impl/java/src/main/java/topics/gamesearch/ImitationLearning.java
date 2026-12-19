// Imitation learning: copy an expert instead of learning from reward. Behaviour cloning records what the
// expert does in the states the expert visits and plays that back; a state the expert never showed gets a
// default move. DAgger (dataset aggregation) then runs the learner itself, asks the expert what it would
// have done in every state the learner reached, adds those answers to the table and repeats.
package topics.gamesearch;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class ImitationLearning {
    private ImitationLearning() {}

    private static final String[] ARROWS = {"↑", "→", "↓", "←"}; // the four moves, in the order they are tried
    private static final int[] ROW_STEP = {-1, 0, 1, 0};
    private static final int[] COL_STEP = {0, 1, 0, -1};
    private static final int DOWN = 2;

    /**
     * A grid with a start and a goal. A move into a wall or off the grid leaves the agent where it is.
     * The floor slopes: when the learner acts, with a fixed probability it slides one cell down instead
     * of making its move. The expert's own demonstrations never slip.
     */
    static final class World {
        final TracedGrid grid;
        final int start;
        final int goal;
        private final double slip;
        private final Prng prng;
        private final int[] distance;

        World(TracedGrid grid, int start, int goal, double slip, Prng prng) {
            this.grid = grid;
            this.start = start;
            this.goal = goal;
            this.slip = slip;
            this.prng = prng;
            // The expert knows the map: it heads for the goal by the shortest way from wherever it is.
            distance = new int[grid.size()];
            Arrays.fill(distance, -1);
            distance[goal] = 0;
            List<Integer> queue = new ArrayList<>(List.of(goal));
            int head = 0;
            while (head < queue.size()) { // breadth-first search outwards from the goal
                int cell = queue.get(head);
                head++;
                for (int move = 0; move < 4; move++) {
                    int beside = after(cell, move);
                    if (distance[beside] == -1) {
                        distance[beside] = distance[cell] + 1;
                        queue.add(beside);
                    }
                }
            }
        }

        /** The cell a move leads to: the same cell when a wall or the edge is in the way. */
        int after(int cell, int move) {
            int r = grid.row(cell) + ROW_STEP[move];
            int c = grid.col(cell) + COL_STEP[move];
            if (r < 0 || r >= grid.rows() || c < 0 || c >= grid.cols() || grid.isWall(r, c)) {
                return cell;
            }
            return grid.cell(r, c);
        }

        /** What the expert would do here: the first move that brings the goal one step closer. */
        int expertMove(int cell) {
            for (int move = 0; move < 4; move++) {
                if (distance[after(cell, move)] < distance[cell]) {
                    return move;
                }
            }
            return 0; // only at the goal, or where the goal cannot be reached
        }

        /** The move actually made when the learner intends `move`: now and then it slides down instead. */
        int slipped(int move) {
            double u = prng.nextDouble();
            return u >= slip ? move : DOWN;
        }

        boolean open(int cell) {
            return !grid.isWall(grid.row(cell), grid.col(cell));
        }
    }

    /**
     * A table from cells to moves, filled in only where the expert has been asked. Everywhere else the
     * learner plays the default: the move that is the answer in the largest number of labelled cells.
     */
    static final class Learner {
        private final World world;
        private final TracedGrid view;
        private final Tracer t;
        final int[] label; // the expert's move for each cell it has labelled
        private final int[] shown;
        private int fallback; // the default move
        int queries; // how many times the expert has been asked
        final List<Integer> visited = new ArrayList<>(); // the cells of the latest walk

        Learner(World world, TracedGrid view, Tracer t) {
            this.world = world;
            this.view = view;
            this.t = t;
            label = new int[world.grid.size()];
            Arrays.fill(label, -1);
            shown = new int[world.grid.size()];
            Arrays.fill(shown, -1);
        }

        int move(int cell) {
            return label[cell] != -1 ? label[cell] : fallback;
        }

        /** Add the expert's answer for one cell to the table. */
        void askExpert(int cell) {
            queries++;
            if (label[cell] == -1) {
                label[cell] = world.expertMove(cell);
                view.markCell(cell, "done");
            }
        }

        /** Retrain: work out the default move again and bring the picture up to date. */
        void fit() {
            int[] counts = new int[4];
            for (int answer : label) {
                if (answer != -1) {
                    counts[answer]++;
                }
            }
            fallback = 0;
            for (int move = 1; move < 4; move++) {
                if (counts[move] > counts[fallback]) {
                    fallback = move;
                }
            }
            TracedGrid grid = world.grid;
            for (int cell = 0; cell < grid.size(); cell++) {
                if (!world.open(cell) || cell == world.goal) {
                    continue;
                }
                if (move(cell) != shown[cell]) {
                    shown[cell] = move(cell);
                    view.setText(grid.row(cell), grid.col(cell), ARROWS[shown[cell]]);
                }
            }
        }

        /**
         * Behaviour cloning's data: the expert walks from the start to the goal and every cell it
         * passes through is labelled with the move it made there.
         */
        void demonstrate(int maxSteps) {
            int cell = world.start;
            int steps = 0;
            while (cell != world.goal && steps < maxSteps) {
                askExpert(cell);
                cell = world.after(cell, world.expertMove(cell));
                steps++;
            }
        }

        /**
         * One episode of the learner acting on its own table, with slips. Leaves the cells it stood in
         * in `visited` and returns whether it reached the goal.
         */
        boolean walk(int maxSteps, boolean show) {
            int cell = world.start;
            visited.clear();
            if (show) {
                view.markCell(cell, "active");
            }
            while (cell != world.goal && visited.size() < maxSteps) {
                visited.add(cell);
                int arrived = world.after(cell, world.slipped(move(cell)));
                if (show && arrived != cell) {
                    view.markCell(cell, label[cell] != -1 ? "done" : "idle");
                    view.markCell(arrived, "active");
                }
                cell = arrived;
            }
            if (show) {
                view.markCell(cell, cell == world.goal ? "target" : label[cell] != -1 ? "done" : "idle");
            }
            return cell == world.goal;
        }

        /** The share of `trials` episodes that reach the goal, in percent. The first can be shown move by move. */
        int successRate(int trials, int maxSteps, boolean show) {
            int reached = 0;
            for (int trial = 0; trial < trials; trial++) {
                boolean success = walk(maxSteps, show && trial == 0);
                if (trial == 0 && show) {
                    t.note("The learner's first test walk " + (success ? "reaches the goal" : "never reaches the goal"));
                }
                reached += success ? 1 : 0;
            }
            return 100 * reached / trials;
        }
    }

    /**
     * Clone the expert, then improve the table for `rounds` rounds: by DAgger (the learner walks, the
     * expert labels where it went) or by cloning alone (the expert simply demonstrates again).
     * Returns the success rate after cloning and after every round.
     */
    static List<Integer> train(Learner learner, String method, int demos, int rounds, int rollouts, int trials,
            int maxSteps, TracedPlot chart, Tracer t) {
        for (int demo = 0; demo < demos; demo++) {
            learner.demonstrate(maxSteps);
        }
        learner.fit();
        List<Integer> rates = new ArrayList<>();
        for (int round = 0; round <= rounds; round++) {
            if (round > 0) {
                for (int rollout = 0; rollout < rollouts; rollout++) {
                    if (method.equals("dagger")) {
                        learner.walk(maxSteps, false);
                        for (int cell : new ArrayList<>(learner.visited)) {
                            learner.askExpert(cell);
                        }
                    } else {
                        learner.demonstrate(maxSteps);
                    }
                }
                learner.fit();
            }
            t.set("round", round);
            t.set("expert queries", learner.queries);
            int labelled = 0;
            for (int answer : learner.label) {
                labelled += answer != -1 ? 1 : 0;
            }
            t.set("labelled cells", labelled);
            int rate = learner.successRate(trials, maxSteps, round == 0 || round == rounds);
            rates.add(rate);
            chart.add("success", round, rate);
            t.set("success %", rate);
        }
        return rates;
    }

    private static int cellAt(TracedGrid world, Json position) {
        return world.cell(position.get(0).asInt(), position.get(1).asInt());
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Labelled by the expert");
        t.legend("active", "Learner");
        t.legend("target", "Goal");
        TracedGrid grid = t.grid("expert", input.get("world"));
        TracedGrid view = t.grid("learner", input.get("world"));
        int start = cellAt(grid, input.get("start"));
        int goal = cellAt(grid, input.get("goal"));
        World world = new World(grid, start, goal, input.get("slip").asDouble(), new Prng(input.get("seed").asLong()));
        grid.markCell(goal, "target");
        view.markCell(goal, "target");
        for (int cell = 0; cell < grid.size(); cell++) {
            if (cell != goal && world.open(cell)) {
                grid.setText(grid.row(cell), grid.col(cell), ARROWS[world.expertMove(cell)]);
            }
        }
        TracedPlot chart = t.plot("success rate", List.of("success"), "round", "walks that reach the goal, %");
        Learner learner = new Learner(world, view, t);
        String method = input.get("method").asString();
        int rounds = input.get("rounds").asInt();
        List<Integer> rates = train(learner, method, input.get("demos").asInt(), rounds, input.get("rollouts").asInt(),
                input.get("trials").asInt(), input.get("max_steps").asInt(), chart, t);
        int last = rates.get(rates.size() - 1);
        if (last == 100) {
            t.note("After " + rounds + " rounds every test walk reaches the goal");
        } else if (method.equals("dagger")) {
            t.note("After " + rounds + " rounds " + last + "% of the test walks reach the goal");
        } else {
            t.note("More demonstrations of the same path add nothing: still " + last + "% after " + rounds + " rounds");
        }
    }
}

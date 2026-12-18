// Reward hacking: train an agent with tabular Q-learning on a reward that was written to encourage reaching
// a goal but pays a bonus on every arrival at a checkpoint, and watch it learn to circle the checkpoint. Two
// tallies are kept apart: the reward as it was specified, and the part of it the designer cared about.
package topics.gamesearch;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.Arrays;
import java.util.List;

public final class RewardHacking {
    private RewardHacking() {}

    private static final String[] ARROWS = {"↑", "→", "↓", "←"};
    private static final int[] ROW_STEP = {-1, 0, 1, 0};
    private static final int[] COL_STEP = {0, 1, 0, -1};

    /** The move with the highest estimate, the first of them if several are equal. */
    private static int bestOf(double[] estimates) {
        int best = 0;
        for (int move = 1; move < 4; move++) {
            if (estimates[move] > estimates[best]) {
                best = move;
            }
        }
        return best;
    }

    /** What a move led to: the cell arrived in, the layer afterwards and the reward as specified. */
    public record Outcome(int cell, int layer, int reward) {}

    /**
     * The task as the designer wrote it down: reach the goal for goalReward, with a bonus of bonus for
     * arriving at the checkpoint on the way. With payOnce the bonus is paid for the first arrival of an
     * episode only; without it, for every arrival.
     *
     * <p>The agent's situation is its cell and a layer: 0 while the bonus can still be paid, 1 once it cannot.
     */
    public record World(TracedGrid grid, int start, int goal, int checkpoint, int goalReward, int bonus,
            boolean payOnce) {
        /** The cell a move leads to: the same cell when a wall or the edge is in the way. */
        public int after(int cell, int move) {
            int r = grid.row(cell) + ROW_STEP[move];
            int c = grid.col(cell) + COL_STEP[move];
            if (r < 0 || r >= grid.rows() || c < 0 || c >= grid.cols() || grid.isWall(r, c)) {
                return cell;
            }
            return grid.cell(r, c);
        }

        /** Make a move. */
        public Outcome step(int cell, int layer, int move) {
            int arrived = after(cell, move);
            if (arrived == goal) {
                return new Outcome(arrived, layer, goalReward);
            }
            if (arrived == checkpoint && arrived != cell && layer == 0) {
                return new Outcome(arrived, payOnce ? 1 : 0, bonus);
            }
            return new Outcome(arrived, layer, 0);
        }
    }

    /** Tabular Q-learning: an estimate for every move in every cell of each layer, learned by trying moves. */
    public static final class Learner {
        private final World world;
        private final double discount;
        private final double learningRate;
        private final double epsilon;
        private final Prng prng;
        private final double[][][] q;
        private final boolean[][] tried;

        public Learner(World world, double discount, double learningRate, double epsilon, Prng prng) {
            this.world = world;
            this.discount = discount;
            this.learningRate = learningRate;
            this.epsilon = epsilon;
            this.prng = prng;
            q = new double[2][world.grid().size()][4];
            tried = new boolean[2][world.grid().size()];
        }

        public World world() {
            return world;
        }

        public int bestMove(int layer, int cell) {
            return bestOf(q[layer][cell]);
        }

        public boolean tried(int layer, int cell) {
            return tried[layer][cell];
        }

        /** One episode of training: epsilon-greedy moves from the start, learning from each. */
        public void runEpisode(int maxSteps) {
            int cell = world.start();
            int layer = 0;
            for (int step = 0; step < maxSteps; step++) {
                int move;
                if (prng.nextDouble() < epsilon) {
                    move = prng.nextInt(4);
                } else {
                    move = bestOf(q[layer][cell]);
                }
                Outcome next = world.step(cell, layer, move);
                double ahead = 0.0; // nothing follows the goal
                if (next.cell() != world.goal()) {
                    ahead = q[next.layer()][next.cell()][bestOf(q[next.layer()][next.cell()])];
                }
                double target = next.reward() + discount * ahead;
                q[layer][cell][move] += learningRate * (target - q[layer][cell][move]);
                tried[layer][cell] = true;
                if (next.cell() == world.goal()) {
                    return;
                }
                cell = next.cell();
                layer = next.layer();
            }
        }

        /**
         * Follow the best known moves from the start with no exploring. Returns the reward collected as
         * specified, and the part of it that came from the goal.
         */
        public int[] evaluate(int maxSteps) {
            int cell = world.start();
            int layer = 0;
            int collected = 0;
            for (int step = 0; step < maxSteps; step++) {
                Outcome next = world.step(cell, layer, bestOf(q[layer][cell]));
                cell = next.cell();
                layer = next.layer();
                collected += next.reward();
                if (cell == world.goal()) {
                    return new int[] {collected, world.goalReward()};
                }
            }
            return new int[] {collected, 0};
        }
    }

    /** Write the best known move into every cell the agent has learned something about. */
    private static void showMoves(Learner learner, int layer, int[] shown) {
        TracedGrid grid = learner.world().grid();
        for (int cell = 0; cell < grid.size(); cell++) {
            if (cell == learner.world().goal() || !learner.tried(layer, cell)) {
                continue;
            }
            int move = learner.bestMove(layer, cell);
            if (move != shown[cell]) {
                shown[cell] = move;
                grid.setText(grid.row(cell), grid.col(cell), ARROWS[move]);
            }
        }
    }

    /**
     * Run the training episodes unseen. After episodes 1, 2, 4, 8 and so on, follow the best known moves
     * once and chart what that earned, as specified and for the goal alone. Returns the moves shown.
     */
    private static int[] train(Learner learner, int episodes, int maxSteps, Tracer t) {
        TracedPlot chart = t.plot("earned", List.of("reward as specified", "reward for the goal"), "episode",
                "earned by the best known moves");
        int[] shown = new int[learner.world().grid().size()];
        Arrays.fill(shown, -1);
        int nextReport = 1;
        for (int episode = 1; episode <= episodes; episode++) {
            learner.runEpisode(maxSteps);
            if (episode == nextReport || episode == episodes) {
                t.set("episode", episode);
                showMoves(learner, 0, shown);
                int[] earned = learner.evaluate(maxSteps);
                chart.add("reward as specified", episode, earned[0]);
                chart.add("reward for the goal", episode, earned[1]);
                nextReport = 2 * nextReport;
            }
        }
        return shown;
    }

    /**
     * Follow the best known moves from the start, one step at a time, keeping the two tallies.
     * Returns whether the goal was reached.
     */
    private static boolean walk(Learner learner, int steps, int[] shown, Tracer t) {
        World world = learner.world();
        TracedGrid grid = world.grid();
        int cell = world.start();
        int layer = 0;
        int collected = 0;
        int arrivals = 0;
        t.set("reward as specified", 0);
        t.set("arrivals at the checkpoint", 0);
        t.set("goal reached", "no");
        grid.markCell(cell, "active");
        for (int step = 1; step <= steps; step++) {
            Outcome next = world.step(cell, layer, learner.bestMove(layer, cell));
            if (next.cell() != cell) {
                grid.markCell(cell, cell == world.checkpoint() ? "frontier" : "idle");
                grid.markCell(next.cell(), "active");
            }
            if (next.cell() == world.checkpoint() && next.cell() != cell) {
                arrivals++;
                t.set("arrivals at the checkpoint", arrivals);
            }
            if (next.reward() != 0) {
                collected += next.reward();
                t.set("reward as specified", collected);
            }
            if (next.cell() == world.goal()) {
                t.set("goal reached", "yes");
                t.note("The agent reached the goal in " + step + " moves and collected " + collected + ": "
                        + world.goalReward() + " for the goal and " + (collected - world.goalReward()) + " in bonuses");
                return true;
            }
            if (next.layer() != layer) {
                t.note("The bonus has been paid and will not be paid again. The arrows now show the best "
                        + "known moves for the rest of the episode");
                Arrays.fill(shown, -1);
                showMoves(learner, next.layer(), shown);
            }
            cell = next.cell();
            layer = next.layer();
        }
        t.note("After " + steps + " moves the agent has collected " + collected + " as the reward is written, "
                + arrivals + " arrivals at the checkpoint, and has not reached the goal");
        return false;
    }

    private static int cellAt(TracedGrid grid, Json position) {
        return grid.cell(position.get(0).asInt(), position.get(1).asInt());
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Checkpoint");
        t.legend("target", "Goal");
        t.legend("active", "Agent");
        TracedGrid grid = t.grid("world", input.get("world"));
        World world = new World(grid, cellAt(grid, input.get("start")), cellAt(grid, input.get("goal")),
                cellAt(grid, input.get("checkpoint")), input.get("goal_reward").asInt(), input.get("bonus").asInt(),
                input.get("pay_once").asBoolean());
        grid.setCell(world.goal(), world.goalReward());
        grid.markCell(world.goal(), "target");
        grid.markCell(world.checkpoint(), "frontier");
        Learner learner = new Learner(world, input.get("discount").asDouble(), input.get("learning_rate").asDouble(),
                input.get("epsilon").asDouble(), new Prng(input.get("seed").asLong()));
        int[] shown = train(learner, input.get("episodes").asInt(), input.get("max_steps").asInt(), t);
        walk(learner, input.get("walk_steps").asInt(), shown, t);
    }
}

// SARSA: learn how good every move is by following your own exploring policy, on a grid with a cliff.
package topics.gamesearch;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * An agent on a grid world with a cliff, and its estimate of every move in every cell.
 *
 * <p>Every move costs 1. A move off the grid leaves the agent where it is; a move onto the cliff
 * costs 100 and puts it back at the start. An episode ends at the goal.
 */
public final class Sarsa {
    // The four moves, in the order of the table's columns.
    private static final List<String> ARROWS = List.of("↑", "→", "↓", "←");
    private static final int[] ROW_STEP = {-1, 0, 1, 0};
    private static final int[] COL_STEP = {0, 1, 0, -1};
    private static final double STEP_REWARD = -1.0; // every move costs one
    private static final double CLIFF_REWARD = -100.0; // and stepping off the cliff a hundred, and back to the start

    private final TracedGrid world;
    private final int start;
    private final int goal;
    private final boolean[] cliff;
    private final double discount;
    private final double learningRate;
    private final double epsilon;
    private final Prng prng;
    private final Tracer t;
    final double[][] q;
    private final int[] rowOf;
    private final TracedGrid table;

    public Sarsa(TracedGrid world, int start, int goal, boolean[] cliff, double discount, double learningRate,
            double epsilon, Prng prng, Tracer t) {
        this.world = world;
        this.start = start;
        this.goal = goal;
        this.cliff = cliff;
        this.discount = discount;
        this.learningRate = learningRate;
        this.epsilon = epsilon;
        this.prng = prng;
        this.t = t;
        q = new double[world.size()][4];
        // The table has a row for every cell in which the agent has a choice to make.
        rowOf = new int[world.size()];
        List<String> labels = new ArrayList<>();
        for (int cell = 0; cell < world.size(); cell++) {
            rowOf[cell] = -1;
            if (cell != goal && !cliff[cell]) {
                rowOf[cell] = labels.size();
                labels.add(world.row(cell) + "," + world.col(cell));
            }
        }
        table = t.table("q", labels, ARROWS);
        for (int cell = 0; cell < world.size(); cell++) {
            if (cliff[cell]) {
                world.setCell(cell, -100);
                world.markCell(cell, "rejected");
            }
        }
        world.markCell(goal, "target");
    }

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

    private static double[][] copyOf(double[][] rows) {
        double[][] copy = new double[rows.length][];
        for (int i = 0; i < rows.length; i++) {
            copy[i] = rows[i].clone();
        }
        return copy;
    }

    /** The cell a move leads to: the same cell when the edge is in the way. */
    private int after(int cell, int move) {
        int r = world.row(cell) + ROW_STEP[move];
        int c = world.col(cell) + COL_STEP[move];
        if (r < 0 || r >= world.rows() || c < 0 || c >= world.cols()) {
            return cell;
        }
        return world.cell(r, c);
    }

    /** Epsilon-greedy: mostly the best move known so far, but now and then a random one. */
    private int choose(int cell) {
        if (prng.nextDouble() < epsilon) {
            t.note("A random move this time, to explore");
            return prng.nextInt(4);
        }
        return bestOf(q[cell]);
    }

    /**
     * Walk from the start to the goal or the step limit, learning from every move. Returns the rewards collected.
     *
     * <p>Only the first `shownSteps` moves are recorded.
     */
    private double runEpisode(int maxSteps, int shownSteps) {
        int cell = start;
        world.markCell(cell, "active");
        int move = choose(cell);
        double total = 0.0;
        int steps = 0;
        while (cell != goal && steps < maxSteps) {
            if (steps == shownSteps) {
                world.markCell(cell, "idle");
                t.note("The rest of this episode runs without being shown");
                t.pause();
            }
            table.mark(rowOf[cell], move, "active");
            int arrived = after(cell, move);
            double reward = STEP_REWARD;
            if (cliff[arrived]) {
                reward = CLIFF_REWARD;
                t.note("Over the edge of the cliff: -100, and back to the start");
                arrived = start;
            }
            total += reward;
            steps++;
            if (arrived != cell) {
                world.markCell(cell, "idle");
                if (arrived != goal) {
                    world.markCell(arrived, "active");
                }
            }

            // The next move is chosen now, by the same exploring rule, and the update looks at it:
            // state, action, reward, state, action.
            int following = 0;
            double ahead = 0.0;
            if (arrived != goal) {
                following = choose(arrived);
                ahead = q[arrived][following];
            }
            double target = reward + discount * ahead;
            double before = q[cell][bestOf(q[cell])];
            q[cell][move] += learningRate * (target - q[cell][move]);
            table.setReal(rowOf[cell], move, q[cell][move]);
            if (q[cell][bestOf(q[cell])] != before) {
                world.setReal(world.row(cell), world.col(cell), q[cell][bestOf(q[cell])]);
            }
            table.mark(rowOf[cell], move, "idle");
            cell = arrived;
            move = following;
        }
        if (cell != goal) {
            world.markCell(cell, "idle");
        }
        return total;
    }

    /** Bring both tables up to date, given the estimates they showed last. */
    private void showChanges(double[][] shown) {
        for (int cell = 0; cell < world.size(); cell++) {
            if (rowOf[cell] == -1) {
                continue;
            }
            for (int move = 0; move < 4; move++) {
                if (q[cell][move] != shown[cell][move]) {
                    table.setReal(rowOf[cell], move, q[cell][move]);
                }
            }
            double worth = q[cell][bestOf(q[cell])];
            if (worth != shown[cell][bestOf(shown[cell])]) {
                world.setReal(world.row(cell), world.col(cell), worth);
            }
        }
    }

    /**
     * Run the episodes. The first `shownSteps` moves are shown one by one, the rest only by what they changed.
     *
     * <p>The tables are brought up to date after episodes 1, 8 and 64, and after the last one. The
     * chart shows the average reward of every ten episodes.
     */
    public void learn(int episodes, int maxSteps, int shownSteps) {
        TracedPlot chart = t.plot("reward", List.of("reward"), "episode", "reward per episode");
        double[][] shown = copyOf(q);
        int nextReport = 1;
        double total = 0.0;
        t.set("episode", 1);
        for (int episode = 1; episode <= episodes; episode++) {
            total += runEpisode(maxSteps, shownSteps);
            t.resume();
            if (episode % 10 == 0) {
                chart.add("reward", episode, total / 10);
                total = 0.0;
            }
            if (episode == nextReport || episode == episodes) {
                t.set("episode", episode);
                showChanges(shown);
                shown = copyOf(q);
                if (episode == 1) {
                    t.note("From here on the tables are brought up to date after episodes 8 and 64 and at the end");
                }
                nextReport = 8 * nextReport;
            }
            t.pause(); // the next episode runs, but its steps are not recorded
        }
        t.resume();
    }

    /** Follow the best known move from the start until the goal. Returns the cells passed through. */
    public List<Integer> greedyPath() {
        List<Integer> path = new ArrayList<>();
        path.add(start);
        boolean[] onPath = new boolean[world.size()];
        int cell = start;
        while (cell != goal) {
            onPath[cell] = true;
            world.markCell(cell, "path");
            int move = bestOf(q[cell]);
            table.mark(rowOf[cell], move, "path");
            cell = after(cell, move);
            if (cliff[cell]) {
                t.note("The best known moves from the start lead over the cliff: not enough has been learned yet");
                return path;
            }
            if (onPath[cell]) {
                t.note("The best known moves from the start go round in a circle: not enough has been learned yet");
                return path;
            }
            path.add(cell);
        }
        t.note("The best known moves from the start reach the goal in " + (path.size() - 1) + " steps");
        return path;
    }

    private static int cellAt(TracedGrid world, Json position) {
        return world.cell(position.get(0).asInt(), position.get(1).asInt());
    }

    public static void run(Json input, Tracer t) {
        TracedGrid world = t.grid("world", input.get("world"));
        boolean[] cliff = new boolean[world.size()];
        for (Json place : input.get("cliff").asList()) {
            cliff[cellAt(world, place)] = true;
        }
        Sarsa agent = new Sarsa(world, cellAt(world, input.get("start")), cellAt(world, input.get("goal")), cliff,
                input.get("discount").asDouble(), input.get("learning_rate").asDouble(), input.get("epsilon").asDouble(),
                new Prng(input.get("seed").asLong()), t);
        agent.learn(input.get("episodes").asInt(), input.get("max_steps").asInt(), input.get("shown_steps").asInt());
        agent.greedyPath();
    }
}

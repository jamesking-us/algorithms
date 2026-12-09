// Q-learning: learn how good every move is in every cell of a grid world, only by trying moves.
package topics.gamesearch;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * An agent in a grid world, and its estimate of every move in every cell.
 *
 * <p>Reaching the goal is worth +1 and falling into the pit -1, and either ends an episode. Every
 * move earns the step reward and always succeeds, except that a move into a wall or off the
 * grid leaves the agent where it is.
 */
public final class QLearning {
    // The four moves, in the order of the table's columns.
    private static final List<String> ARROWS = List.of("↑", "→", "↓", "←");
    private static final int[] ROW_STEP = {-1, 0, 1, 0};
    private static final int[] COL_STEP = {0, 1, 0, -1};

    private final TracedGrid world;
    private final int start;
    private final int goal;
    private final int pit;
    private final double stepReward;
    private final double discount;
    private final double learningRate;
    private final double epsilon;
    private final Prng prng;
    private final Tracer t;
    private final double[][] q;
    private final boolean[][] tried;
    private final int[] rowOf;
    private final TracedGrid table;

    public QLearning(TracedGrid world, int start, int goal, int pit, double stepReward, double discount,
            double learningRate, double epsilon, Prng prng, Tracer t) {
        this.world = world;
        this.start = start;
        this.goal = goal;
        this.pit = pit;
        this.stepReward = stepReward;
        this.discount = discount;
        this.learningRate = learningRate;
        this.epsilon = epsilon;
        this.prng = prng;
        this.t = t;
        q = new double[world.size()][4];
        tried = new boolean[world.size()][4];
        // The table has a row for every cell in which the agent has a choice to make.
        rowOf = new int[world.size()];
        List<String> labels = new ArrayList<>();
        for (int cell = 0; cell < world.size(); cell++) {
            rowOf[cell] = -1;
            if (cell != goal && cell != pit && !world.isWall(world.row(cell), world.col(cell))) {
                rowOf[cell] = labels.size();
                labels.add(world.row(cell) + "," + world.col(cell));
            }
        }
        table = t.table("q", labels, ARROWS);
        world.setCell(goal, 100);
        world.markCell(goal, "target");
        world.setCell(pit, -100);
        world.markCell(pit, "rejected");
    }

    /** A value as a whole number of hundredths, rounded to the nearest: the cells on screen hold integers. */
    private static int hundredths(double value) {
        if (value < 0) {
            return -(int) (-value * 100.0 + 0.5);
        }
        return (int) (value * 100.0 + 0.5);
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

    private static boolean[][] copyOf(boolean[][] rows) {
        boolean[][] copy = new boolean[rows.length][];
        for (int i = 0; i < rows.length; i++) {
            copy[i] = rows[i].clone();
        }
        return copy;
    }

    /** The cell a move leads to: the same cell when a wall or the edge is in the way. */
    private int after(int cell, int move) {
        int r = world.row(cell) + ROW_STEP[move];
        int c = world.col(cell) + COL_STEP[move];
        if (r < 0 || r >= world.rows() || c < 0 || c >= world.cols() || world.isWall(r, c)) {
            return cell;
        }
        return world.cell(r, c);
    }

    /** What being in a cell is worth: the exits are given, elsewhere it is the estimate of the best move. */
    private double worth(int cell) {
        if (cell == goal) {
            return 1.0;
        }
        if (cell == pit) {
            return -1.0;
        }
        return q[cell][bestOf(q[cell])];
    }

    /** Mostly the best move known so far, but now and then a random one, so that every move gets tried. */
    private int choose(int cell) {
        if (prng.nextDouble() < epsilon) {
            t.note("A random move this time, to explore");
            return prng.nextInt(4);
        }
        return bestOf(q[cell]);
    }

    /** Walk from the start until an exit or the step limit, learning from every move. Returns the steps taken. */
    private int runEpisode(int maxSteps) {
        int cell = start;
        world.markCell(cell, "active");
        int steps = 0;
        while (cell != goal && cell != pit && steps < maxSteps) {
            int move = choose(cell);
            table.mark(rowOf[cell], move, "active");
            int arrived = after(cell, move);
            if (arrived != cell) {
                world.markCell(cell, "idle");
                if (arrived != goal && arrived != pit) {
                    world.markCell(arrived, "active");
                }
            }
            steps++;

            // What the move turned out to be worth: its reward, and the discounted worth of where it led.
            double target = stepReward + discount * worth(arrived);
            t.set("target", hundredths(target));
            int before = hundredths(worth(cell));
            // Move the estimate part of the way from what it was towards the target.
            q[cell][move] += learningRate * (target - q[cell][move]);
            tried[cell][move] = true;
            table.set(rowOf[cell], move, hundredths(q[cell][move]));
            if (hundredths(worth(cell)) != before) {
                world.setCell(cell, hundredths(worth(cell)));
            }
            table.mark(rowOf[cell], move, "idle");
            cell = arrived;
        }
        if (cell != goal && cell != pit) {
            world.markCell(cell, "idle");
        }
        t.set("target", null);
        return steps;
    }

    /** Bring both tables up to date, given the estimates they showed last. */
    private void showChanges(double[][] shown, boolean[][] shownTried) {
        for (int cell = 0; cell < world.size(); cell++) {
            if (rowOf[cell] == -1) {
                continue;
            }
            for (int move = 0; move < 4; move++) {
                boolean changed = hundredths(q[cell][move]) != hundredths(shown[cell][move]);
                if (tried[cell][move] && (changed || !shownTried[cell][move])) {
                    table.set(rowOf[cell], move, hundredths(q[cell][move]));
                }
            }
            if (hundredths(worth(cell)) != hundredths(shown[cell][bestOf(shown[cell])])) {
                world.setCell(cell, hundredths(worth(cell)));
            }
        }
    }

    /**
     * Run the episodes. The first is shown move by move, the rest only by what they changed.
     *
     * <p>The tables are brought up to date after episodes 2, 4, 8 and so on, and after the last one.
     * The chart shows the average length of the episodes since the previous point.
     */
    public void learn(int episodes, int maxSteps) {
        TracedPlot chart = t.plot("length", List.of("steps"), "episode", "steps per episode");
        double[][] shown = copyOf(q);
        boolean[][] shownTried = copyOf(tried);
        int nextReport = 1;
        int steps = 0;
        int since = 0;
        t.set("episode", 1);
        for (int episode = 1; episode <= episodes; episode++) {
            steps += runEpisode(maxSteps);
            since++;
            if (episode != nextReport && episode != episodes) {
                continue;
            }
            if (episode > 1) {
                t.resume();
                t.set("episode", episode);
                showChanges(shown, shownTried);
            }
            chart.add("steps", episode, (double) steps / since);
            if (episode == episodes) {
                break;
            }
            if (episode == 1) {
                t.note("Later episodes repeat exactly these steps. From here on the tables are "
                        + "brought up to date after episodes 2, 4, 8 and so on");
            }
            shown = copyOf(q);
            shownTried = copyOf(tried);
            nextReport = 2 * nextReport;
            steps = 0;
            since = 0;
            t.pause(); // the episodes up to the next report run, but their steps are not recorded
        }
    }

    /** Follow the best known move from the start until an exit. Returns the cells passed through. */
    public List<Integer> greedyPath() {
        List<Integer> path = new ArrayList<>();
        path.add(start);
        boolean[] onPath = new boolean[world.size()];
        int cell = start;
        while (cell != goal && cell != pit) {
            onPath[cell] = true;
            world.markCell(cell, "path");
            int move = bestOf(q[cell]);
            table.mark(rowOf[cell], move, "path");
            cell = after(cell, move);
            if (onPath[cell]) {
                t.note("The best known moves from the start never reach an exit: not enough has been learned yet");
                return path;
            }
            path.add(cell);
        }
        int steps = path.size() - 1;
        if (cell == goal) {
            t.note("The best known moves from the start reach the goal in " + steps + " steps");
        } else {
            t.note("The best known moves from the start end in the pit after " + steps + " steps");
        }
        return path;
    }

    private static int cellAt(TracedGrid world, Json position) {
        return world.cell(position.get(0).asInt(), position.get(1).asInt());
    }

    public static void run(Json input, Tracer t) {
        TracedGrid world = t.grid("world", input.get("world"));
        QLearning agent = new QLearning(world, cellAt(world, input.get("start")), cellAt(world, input.get("goal")),
                cellAt(world, input.get("pit")), input.get("step_reward").asDouble(), input.get("discount").asDouble(),
                input.get("learning_rate").asDouble(), input.get("epsilon").asDouble(),
                new Prng(input.get("seed").asLong()), t);
        agent.learn(input.get("episodes").asInt(), input.get("max_steps").asInt());
        agent.greedyPath();
    }
}

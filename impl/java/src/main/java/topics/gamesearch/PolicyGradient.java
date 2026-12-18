// Policy gradient (REINFORCE): keep a preference for every move in every cell, turn the preferences into
// probabilities with a softmax, walk whole episodes by sampling from them, and after each episode push the
// preference of every move made up or down in proportion to the return that followed it.
package topics.gamesearch;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/**
 * An agent in a grid world whose only knowledge is a table of preferences, one per move per cell.
 *
 * <p>Every move earns the step reward (a cost, when it is negative), reaching the goal earns the goal
 * reward as well and ends the episode. A move into a wall or off the grid leaves the agent where it is.
 */
public final class PolicyGradient {
    // The four moves, in the order of the table's columns.
    private static final List<String> ARROWS = List.of("↑", "→", "↓", "←");
    private static final int[] ROW_STEP = {-1, 0, 1, 0};
    private static final int[] COL_STEP = {0, 1, 0, -1};

    /** One walk through the world: the cells stood in, the moves made there and the rewards they earned. */
    private record Episode(List<Integer> cells, List<Integer> moves, List<Double> rewards) {}

    private final TracedGrid world;
    private final int start;
    private final int goal;
    private final double stepReward;
    private final double goalReward;
    private final double discount;
    private final double learningRate;
    private final boolean useBaseline;
    private final Prng prng;
    private final Tracer t;
    private final double[][] preference;
    private double baseline; // the average of the returns seen in earlier episodes
    private int seen; // how many returns that average is over
    private final int[] rowOf;
    private final TracedGrid table;
    private final int[][] shown; // the percentages the table shows
    private final int[] shownArrow;

    public PolicyGradient(TracedGrid world, int start, int goal, double stepReward, double goalReward,
            double discount, double learningRate, boolean useBaseline, Prng prng, Tracer t) {
        this.world = world;
        this.start = start;
        this.goal = goal;
        this.stepReward = stepReward;
        this.goalReward = goalReward;
        this.discount = discount;
        this.learningRate = learningRate;
        this.useBaseline = useBaseline;
        this.prng = prng;
        this.t = t;
        preference = new double[world.size()][4];
        shown = new int[world.size()][4];
        shownArrow = new int[world.size()];
        // The table has a row for every cell in which the agent has a choice to make.
        rowOf = new int[world.size()];
        List<String> labels = new ArrayList<>();
        for (int cell = 0; cell < world.size(); cell++) {
            Arrays.fill(shown[cell], -1);
            shownArrow[cell] = -1;
            rowOf[cell] = -1;
            if (cell != goal && !world.isWall(world.row(cell), world.col(cell))) {
                rowOf[cell] = labels.size();
                labels.add(world.row(cell) + "," + world.col(cell));
            }
        }
        table = t.table("policy", labels, ARROWS);
        world.markCell(goal, "target");
    }

    /** Probabilities proportional to exp(preference). The largest is subtracted first so exp cannot overflow. */
    public static double[] softmax(double[] preferences) {
        double top = preferences[0];
        for (double value : preferences) {
            if (value > top) {
                top = value;
            }
        }
        double[] weights = new double[preferences.length];
        double total = 0.0;
        for (int move = 0; move < preferences.length; move++) {
            weights[move] = Fmath.exp(preferences[move] - top);
            total += weights[move];
        }
        for (int move = 0; move < weights.length; move++) {
            weights[move] /= total;
        }
        return weights;
    }

    /** The move whose slice of [0, 1) contains u, the slices being as wide as the probabilities. */
    public static int sample(double[] probabilities, double u) {
        double edge = 0.0;
        for (int move = 0; move < probabilities.length - 1; move++) {
            edge += probabilities[move];
            if (u < edge) {
                return move;
            }
        }
        return probabilities.length - 1;
    }

    /** The return after each step: its reward plus the discounted return of the rest of the episode. */
    public static double[] returnsOf(List<Double> rewards, double discount) {
        double[] result = new double[rewards.size()];
        double after = 0.0;
        for (int step = rewards.size() - 1; step >= 0; step--) {
            after = rewards.get(step) + discount * after;
            result[step] = after;
        }
        return result;
    }

    /** A probability as a whole number of percent, rounded to the nearest. */
    private static int percent(double probability) {
        return (int) (probability * 100.0 + 0.5);
    }

    /** A value rounded to two decimal places, for showing. */
    private static double twoPlaces(double value) {
        if (value < 0) {
            return -(int) (-value * 100.0 + 0.5) / 100.0;
        }
        return (int) (value * 100.0 + 0.5) / 100.0;
    }

    /** The position of the largest value, the first of them if several are equal. */
    private static int bestOf(double[] values) {
        int best = 0;
        for (int move = 1; move < values.length; move++) {
            if (values[move] > values[best]) {
                best = move;
            }
        }
        return best;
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

    /** Walk from the start, sampling every move from the policy, until the goal or the step limit. */
    private Episode runEpisode(int maxSteps) {
        List<Integer> cells = new ArrayList<>();
        List<Integer> moves = new ArrayList<>();
        List<Double> rewards = new ArrayList<>();
        int cell = start;
        world.markCell(cell, "active");
        while (cell != goal && moves.size() < maxSteps) {
            int move = sample(softmax(preference[cell]), prng.nextDouble());
            int arrived = after(cell, move);
            cells.add(cell);
            moves.add(move);
            rewards.add(stepReward + (arrived == goal ? goalReward : 0.0));
            if (arrived != cell) {
                world.markCell(cell, "idle");
                world.markCell(arrived, "active");
            }
            cell = arrived;
        }
        world.markCell(cell, cell == goal ? "target" : "idle");
        return new Episode(cells, moves, rewards);
    }

    /**
     * The REINFORCE update. For every step of the episode, move the preferences of its cell along the
     * gradient of log(probability of the move made), scaled by the return that followed, less the baseline.
     */
    private void learnFrom(Episode walked) {
        double[] returns = returnsOf(walked.rewards(), discount);
        double subtracted = useBaseline ? baseline : 0.0;
        for (int step = 0; step < walked.moves().size(); step++) {
            int cell = walked.cells().get(step);
            double[] probabilities = softmax(preference[cell]);
            double signal = returns[step] - subtracted;
            for (int move = 0; move < 4; move++) {
                // d log p(made) / d preference(move) is 1 - p for the move made and -p for the others.
                double gradient = (move == walked.moves().get(step) ? 1.0 : 0.0) - probabilities[move];
                preference[cell][move] += learningRate * signal * gradient;
            }
        }
        for (double value : returns) {
            seen++;
            baseline += (value - baseline) / seen;
        }
    }

    /** Bring the table of probabilities and the arrows on the grid up to date. */
    private void show() {
        for (int cell = 0; cell < world.size(); cell++) {
            if (rowOf[cell] == -1) {
                continue;
            }
            double[] probabilities = softmax(preference[cell]);
            for (int move = 0; move < 4; move++) {
                if (percent(probabilities[move]) != shown[cell][move]) {
                    shown[cell][move] = percent(probabilities[move]);
                    table.set(rowOf[cell], move, shown[cell][move]);
                }
            }
            int likeliest = bestOf(probabilities);
            if (likeliest != shownArrow[cell]) {
                shownArrow[cell] = likeliest;
                world.setText(world.row(cell), world.col(cell), ARROWS.get(likeliest));
            }
        }
    }

    /**
     * Run the episodes. The first is shown move by move; after that the table is brought up to date after
     * episodes 4, 16, 64 and so on, and the chart gets the average return of every `chartEvery` episodes.
     */
    public void train(int episodes, int maxSteps, int chartEvery) {
        TracedPlot chart = t.plot("return", List.of("average return"), "episode", "return per episode");
        show();
        int nextReport = 1;
        double total = 0.0;
        t.set("episode", 1);
        for (int episode = 1; episode <= episodes; episode++) {
            Episode walked = runEpisode(maxSteps);
            for (double reward : walked.rewards()) {
                total += reward;
            }
            if (episode == 1) {
                t.note("The episode ended after " + walked.moves().size() + " moves. Now every move made is pushed "
                        + "up or down by the return that followed it");
            }
            learnFrom(walked);
            t.resume(); // if it was paused: what follows is recorded
            if (episode % chartEvery == 0) {
                chart.add("average return", episode, total / chartEvery);
                total = 0.0;
            }
            if (episode == nextReport || episode == episodes) {
                t.set("episode", episode);
                if (useBaseline) {
                    t.set("baseline", twoPlaces(baseline));
                }
                show();
                if (episode == 1 && episodes > 1) {
                    t.note("Later episodes repeat exactly this. From here on the table is brought up to date "
                            + "after episodes 4, 16, 64 and so on");
                }
                nextReport = 4 * nextReport;
            }
            if (episode < episodes) {
                t.pause(); // the next episode runs, but its moves are not recorded
            }
        }
    }

    /** Follow the likeliest move from the start until the goal. Returns the cells passed through. */
    public List<Integer> likeliestPath() {
        List<Integer> path = new ArrayList<>();
        path.add(start);
        boolean[] onPath = new boolean[world.size()];
        int cell = start;
        while (cell != goal) {
            onPath[cell] = true;
            world.markCell(cell, "path");
            int move = bestOf(softmax(preference[cell]));
            table.mark(rowOf[cell], move, "path");
            cell = after(cell, move);
            if (onPath[cell]) {
                t.note("The likeliest moves from the start never reach the goal");
                return path;
            }
            path.add(cell);
        }
        t.note("The likeliest moves from the start reach the goal in " + (path.size() - 1) + " steps");
        return path;
    }

    private static int cellAt(TracedGrid world, Json position) {
        return world.cell(position.get(0).asInt(), position.get(1).asInt());
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Agent");
        t.legend("target", "Goal");
        t.legend("path", "Likeliest moves");
        TracedGrid world = t.grid("world", input.get("world"));
        PolicyGradient agent = new PolicyGradient(world, cellAt(world, input.get("start")),
                cellAt(world, input.get("goal")), input.get("step_reward").asDouble(),
                input.get("goal_reward").asDouble(), input.get("discount").asDouble(),
                input.get("learning_rate").asDouble(), input.get("baseline").asBoolean(),
                new Prng(input.get("seed").asLong()), t);
        agent.train(input.get("episodes").asInt(), input.get("max_steps").asInt(), input.get("chart_every").asInt());
        agent.likeliestPath();
    }
}

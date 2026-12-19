// One-step actor-critic: learn a policy (the actor) and an estimate of how good each state is (the critic)
// together. After every single move the critic compares what it expected with the reward received plus what
// it expects from the next state; that difference, the temporal-difference error, corrects the critic and
// tells the actor whether the move was better or worse than usual. REINFORCE, which waits for the end of the
// episode and uses the whole return, is included for comparison.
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
 * An agent in a grid world. Every move earns the step reward (a cost, when it is negative) and
 * reaching the goal ends the episode. A move into a wall or off the grid leaves the agent where it is.
 *
 * <p>The actor is a table of preferences, one per move per cell, turned into probabilities by a softmax.
 * The critic is a table with one number per cell: the return it expects from there on.
 */
public final class ActorCritic {
    private static final String[] ARROWS = {"↑", "→", "↓", "←"}; // the four moves, in the order of the preferences
    private static final int[] ROW_STEP = {-1, 0, 1, 0};
    private static final int[] COL_STEP = {0, 1, 0, -1};

    private final TracedGrid world;
    final int start;
    final int goal;
    private final double stepReward;
    private final double discount;
    private final double actorRate;
    private final double criticRate;
    private final Prng prng;
    final double[][] preference;
    final double[] value; // the critic; the goal's entry stays 0

    ActorCritic(TracedGrid world, int start, int goal, double stepReward, double discount, double actorRate,
            double criticRate, Prng prng) {
        this.world = world;
        this.start = start;
        this.goal = goal;
        this.stepReward = stepReward;
        this.discount = discount;
        this.actorRate = actorRate;
        this.criticRate = criticRate;
        this.prng = prng;
        preference = new double[world.size()][4];
        value = new double[world.size()];
    }

    /** Probabilities proportional to exp(preference). The largest is subtracted first so exp cannot overflow. */
    static double[] softmax(double[] preferences) {
        double top = preferences[0];
        for (double value : preferences) {
            if (value > top) {
                top = value;
            }
        }
        double[] weights = new double[preferences.length];
        double total = 0.0;
        for (int move = 0; move < weights.length; move++) {
            weights[move] = Fmath.exp(preferences[move] - top);
            total += weights[move];
        }
        for (int move = 0; move < weights.length; move++) {
            weights[move] = weights[move] / total;
        }
        return weights;
    }

    /** The move whose slice of [0, 1) contains u, the slices being as wide as the probabilities. */
    static int sample(double[] probabilities, double u) {
        double edge = 0.0;
        for (int move = 0; move < probabilities.length - 1; move++) {
            edge += probabilities[move];
            if (u < edge) {
                return move;
            }
        }
        return probabilities.length - 1;
    }

    /** The position of the largest value, the first of them if several are equal. */
    static int bestOf(double[] values) {
        int best = 0;
        for (int move = 1; move < values.length; move++) {
            if (values[move] > values[best]) {
                best = move;
            }
        }
        return best;
    }

    /** A value rounded to two decimal places, for showing. */
    static double twoPlaces(double value) {
        if (value < 0) {
            return -(int) (-value * 100.0 + 0.5) / 100.0;
        }
        return (int) (value * 100.0 + 0.5) / 100.0;
    }

    /** The cell a move leads to: the same cell when a wall or the edge is in the way. */
    int after(int cell, int move) {
        int r = world.row(cell) + ROW_STEP[move];
        int c = world.col(cell) + COL_STEP[move];
        if (r < 0 || r >= world.rows() || c < 0 || c >= world.cols() || world.isWall(r, c)) {
            return cell;
        }
        return world.cell(r, c);
    }

    /**
     * Move the preferences of a cell along the gradient of log(probability of the move made),
     * scaled by a signal that says how good the move turned out to be.
     */
    void reinforce(int cell, int move, double signal) {
        double[] probabilities = softmax(preference[cell]);
        for (int other = 0; other < 4; other++) {
            // d log p(made) / d preference(other) is 1 - p for the move made and -p for the others.
            double gradient = (other == move ? 1.0 : 0.0) - probabilities[other];
            preference[cell][other] += actorRate * signal * gradient;
        }
    }

    /** One episode in which both tables are updated after every move. Returns the episode's return. */
    double actorCriticEpisode(int maxSteps, Display watcher) {
        int cell = start;
        double total = 0.0;
        int steps = 0;
        while (cell != goal && steps < maxSteps) {
            int move = sample(softmax(preference[cell]), prng.nextDouble());
            int arrived = after(cell, move);
            // The temporal-difference error: the reward plus what the critic expects next, less what it expected.
            double error = stepReward + discount * value[arrived] - value[cell];
            value[cell] += criticRate * error;
            reinforce(cell, move, error);
            total += stepReward;
            steps++;
            if (watcher != null) {
                watcher.moved(cell, arrived, error);
            }
            cell = arrived;
        }
        return total;
    }

    /**
     * One episode of REINFORCE: walk to the end first, then update every move made by the return
     * that followed it. Returns the episode's return.
     */
    double reinforceEpisode(int maxSteps, Display watcher) {
        List<Integer> cells = new ArrayList<>();
        List<Integer> moves = new ArrayList<>();
        int cell = start;
        while (cell != goal && moves.size() < maxSteps) {
            int move = sample(softmax(preference[cell]), prng.nextDouble());
            int arrived = after(cell, move);
            cells.add(cell);
            moves.add(move);
            if (watcher != null) {
                watcher.moved(cell, arrived, 0.0);
            }
            cell = arrived;
        }
        double after = 0.0;
        double[] returns = new double[moves.size()];
        for (int step = moves.size() - 1; step >= 0; step--) {
            after = stepReward + discount * after;
            returns[step] = after;
        }
        for (int step = 0; step < moves.size(); step++) {
            reinforce(cells.get(step), moves.get(step), returns[step]);
        }
        return stepReward * moves.size();
    }

    /** The pictures of one agent: its likeliest move in every cell and, for actor-critic, the critic's values. */
    static final class Display {
        private final ActorCritic agent;
        final TracedGrid world;
        private final TracedGrid critic; // null when the method shown has no critic
        private final Tracer t;
        private final int[] arrow;
        private int at; // where the agent is in the episode that is shown in full

        Display(ActorCritic agent, TracedGrid world, TracedGrid critic, Tracer t) {
            this.agent = agent;
            this.world = world;
            this.critic = critic;
            this.t = t;
            arrow = new int[world.size()];
            Arrays.fill(arrow, -1);
            at = agent.start;
        }

        /**
         * One move of the episode that is shown in full: where the agent went and, for actor-critic,
         * the error the critic found and the value it corrected.
         */
        void moved(int cell, int arrived, double error) {
            if (critic != null) {
                t.set("TD error", twoPlaces(error));
                critic.setReal(world.row(cell), world.col(cell), twoPlaces(agent.value[cell]));
            }
            if (arrived != cell) {
                world.markCell(cell, "idle");
                world.markCell(arrived, arrived == agent.goal ? "target" : "active");
                at = arrived;
            }
        }

        /** Take the agent off the grid when the episode shown in full is over. */
        void clearWalk() {
            if (at != agent.goal) {
                world.markCell(at, "idle");
            }
            if (critic != null) {
                t.set("TD error", null);
            }
        }

        void show() {
            for (int cell = 0; cell < world.size(); cell++) {
                int r = world.row(cell);
                int c = world.col(cell);
                if (world.isWall(r, c) || cell == agent.goal) {
                    continue;
                }
                int likeliest = bestOf(softmax(agent.preference[cell]));
                if (likeliest != arrow[cell]) {
                    arrow[cell] = likeliest;
                    world.setText(r, c, ARROWS[likeliest]);
                }
                if (critic != null) {
                    critic.setReal(r, c, twoPlaces(agent.value[cell]));
                }
            }
        }
    }

    /**
     * Run the episodes and chart the average return of every chartEvery of them. With a display, the
     * first episode is shown move by move and the tables after episodes 4, 16, 64 and so on.
     * Returns the charted averages.
     */
    static List<Double> train(ActorCritic agent, String method, int episodes, int maxSteps, int chartEvery,
            TracedPlot chart, Display display, Tracer t) {
        List<Double> averages = new ArrayList<>();
        double total = 0.0;
        int nextReport = 1;
        if (display != null) {
            display.show();
            t.set("episode", 1);
        }
        for (int episode = 1; episode <= episodes; episode++) {
            Display watcher = episode == 1 ? display : null;
            if (watcher != null) {
                display.world.markCell(agent.start, "active");
            }
            if (method.equals("actor-critic")) {
                total += agent.actorCriticEpisode(maxSteps, watcher);
            } else {
                total += agent.reinforceEpisode(maxSteps, watcher);
            }
            if (episode % chartEvery == 0) {
                double average = total / chartEvery;
                averages.add(average);
                chart.add(method, episode, average);
                total = 0.0;
            }
            if (display != null && (episode == nextReport || episode == episodes)) {
                t.set("episode", episode);
                display.show();
                if (episode == 1) {
                    display.clearWalk();
                }
                if (episode == 1 && episodes > 1) {
                    t.note("Later episodes repeat exactly this. From here on the tables are brought up to date "
                            + "after episodes 4, 16, 64 and so on");
                }
                nextReport = 4 * nextReport;
            }
        }
        return averages;
    }

    /**
     * Follow the likeliest move from the start. Returns the number of steps to the goal, or -1 if
     * the moves go round in a circle.
     */
    static int likeliestPath(ActorCritic agent, TracedGrid world, Tracer t) {
        boolean[] onPath = new boolean[world.size()];
        int cell = agent.start;
        int steps = 0;
        while (cell != agent.goal) {
            onPath[cell] = true;
            world.markCell(cell, "path");
            cell = agent.after(cell, bestOf(softmax(agent.preference[cell])));
            if (onPath[cell]) {
                t.note("The likeliest moves from the start never reach the goal");
                return -1;
            }
            steps++;
        }
        t.note("The likeliest moves from the start reach the goal in " + steps + " steps");
        return steps;
    }

    private static int cellAt(TracedGrid world, Json position) {
        return world.cell(position.get(0).asInt(), position.get(1).asInt());
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Agent");
        t.legend("target", "Goal");
        t.legend("path", "Likeliest moves");
        List<String> methods = new ArrayList<>();
        for (Json method : input.get("methods").asList()) {
            methods.add(method.asString());
        }
        TracedGrid world = t.grid("policy", input.get("world"));
        int start = cellAt(world, input.get("start"));
        int goal = cellAt(world, input.get("goal"));
        world.markCell(goal, "target");
        TracedGrid critic = null;
        if (methods.get(methods.size() - 1).equals("actor-critic")) {
            critic = t.grid("critic", input.get("world"));
            critic.markCell(goal, "target");
        }
        TracedPlot chart = t.plot("return", methods, "episode", "return per episode");
        for (int k = 0; k < methods.size(); k++) {
            // Every method starts from the same seed. Only the last one listed is shown in the grids.
            ActorCritic agent = new ActorCritic(world, start, goal, input.get("step_reward").asDouble(),
                    input.get("discount").asDouble(), input.get("actor_rate").asDouble(),
                    input.get("critic_rate").asDouble(), new Prng(input.get("seed").asLong()));
            boolean last = k == methods.size() - 1;
            train(agent, methods.get(k), input.get("episodes").asInt(), input.get("max_steps").asInt(),
                    input.get("chart_every").asInt(), chart, last ? new Display(agent, world, critic, t) : null, t);
            if (last) {
                likeliestPath(agent, world, t);
            }
        }
    }
}

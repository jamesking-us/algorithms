// Policy iteration: work out what a fixed plan is worth, improve the plan with that, and repeat until it holds.
package topics.gamesearch;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/**
 * Reaching the goal is worth +1 and falling into the pit -1, and either ends the game. Every
 * other move earns the step reward and always succeeds. The policy is an arrow out of every cell.
 */
public final class PolicyIteration {
    private static final String ARROWS = "↑→↓←"; // the four moves, in the order a cell's neighbours are listed
    private static final int[] ROW_STEP = {-1, 0, 1, 0};
    private static final int[] COL_STEP = {0, 1, 0, -1};

    /** The open cells of a map as the states of a graph, with an arrow to each open cell next door. */
    public static final class GridWorld {
        private final int rows;
        private final int cols;
        private final List<Integer> row = new ArrayList<>();
        private final List<Integer> col = new ArrayList<>();
        final int[][] state; // the state of each open cell, or -1 for a wall

        GridWorld(List<String> cells) {
            rows = cells.size();
            cols = cells.get(0).length();
            state = new int[rows][cols];
            for (int r = 0; r < rows; r++) {
                for (int c = 0; c < cols; c++) {
                    state[r][c] = -1;
                    if (cells.get(r).charAt(c) != '#') {
                        state[r][c] = row.size();
                        row.add(r);
                        col.add(c);
                    }
                }
            }
        }

        /** The state one move away, or -1 if a wall or the edge is in the way. */
        int nextTo(int s, int move) {
            int r = row.get(s) + ROW_STEP[move];
            int c = col.get(s) + COL_STEP[move];
            if (r < 0 || r >= rows || c < 0 || c >= cols) {
                return -1;
            }
            return state[r][c];
        }

        /** States where the cells are; the exits have no way out. */
        Json drawing(int goal, int pit) {
            List<String> nodes = new ArrayList<>();
            List<String> edges = new ArrayList<>();
            for (int s = 0; s < row.size(); s++) {
                double x = (col.get(s) + 0.5) / cols;
                double y = (row.get(s) + 0.5) / rows;
                nodes.add("{\"label\": \"" + row.get(s) + "," + col.get(s) + "\", \"x\": " + x + ", \"y\": " + y + "}");
                if (s != goal && s != pit) {
                    for (int move = 0; move < 4; move++) {
                        if (nextTo(s, move) != -1) {
                            edges.add("[" + s + ", " + nextTo(s, move) + "]");
                        }
                    }
                }
            }
            return Json.parse("{\"directed\": true, \"nodes\": [" + String.join(", ", nodes)
                    + "], \"edges\": [" + String.join(", ", edges) + "]}");
        }
    }

    private final GridWorld world;
    private final TracedGraph graph;
    private final int goal;
    private final int pit;
    private final double stepReward;
    private final double discount;
    private final Tracer t;
    final double[] values; // what each state is worth under the current policy, as far as it has been worked out
    final int[] policy; // the state each state's arrow leads to; -1 at the exits

    PolicyIteration(GridWorld world, TracedGraph graph, int goal, int pit, double stepReward, double discount, Tracer t) {
        this.world = world;
        this.graph = graph;
        this.goal = goal;
        this.pit = pit;
        this.stepReward = stepReward;
        this.discount = discount;
        this.t = t;
        values = new double[graph.size()];
        values[goal] = 1.0;
        values[pit] = -1.0;
        policy = new int[graph.size()];
        Arrays.fill(policy, -1);
    }

    /** Whether the player has a move to choose in this state. */
    private boolean chooses(int s) {
        return s != goal && s != pit && policy[s] != -1;
    }

    /** Every cell starts with the same move where it can make it, or the next one clockwise that it can. */
    private void firstPolicy(int firstMove) {
        for (int s = 0; s < graph.size(); s++) {
            if (s == goal || s == pit) {
                continue;
            }
            for (int turn = 0; turn < 4; turn++) {
                int target = world.nextTo(s, (firstMove + turn) % 4);
                if (target != -1) {
                    policy[s] = target;
                    graph.markEdge(s, target, "tree");
                    break;
                }
            }
        }
    }

    /** One pass of the update V(s) = step reward + discount × V(where the arrow leads), in place. */
    private double sweep() {
        double largest = 0.0;
        for (int s = 0; s < graph.size(); s++) {
            if (!chooses(s)) {
                continue;
            }
            graph.markNode(s, "active");
            double value = stepReward + discount * values[policy[s]];
            double change = value - values[s];
            if (change < 0) {
                change = -change;
            }
            largest = Math.max(largest, change);
            values[s] = value;
            graph.setValue(s, value);
            graph.markNode(s, "idle");
        }
        return largest;
    }

    /**
     * Find what the current policy is worth from every cell by sweeping until the values settle.
     *
     * <p>With `shown` the first sweep is recorded state by state; the rest only by their result.
     */
    private int evaluate(double tolerance, int maxSweeps, boolean shown) {
        double[] before = values.clone();
        if (!shown) {
            t.pause();
        }
        int sweeps = 0;
        while (true) {
            double change = sweep();
            sweeps++;
            if (sweeps == 1 && shown) {
                t.note("Later sweeps repeat these steps until no value moves by more than the tolerance");
                t.pause();
            }
            if (change < tolerance || sweeps == maxSweeps) {
                break;
            }
        }
        t.resume();
        for (int s = 0; s < graph.size(); s++) {
            if (values[s] != before[s]) {
                graph.setValue(s, values[s]); // what the unrecorded sweeps changed
            }
        }
        return sweeps;
    }

    /** Point every arrow at the neighbour that is worth most, if it is better than where it points now. */
    private int improve() {
        int changed = 0;
        for (int s = 0; s < graph.size(); s++) {
            if (!chooses(s)) {
                continue;
            }
            graph.markNode(s, "active");
            int best = policy[s];
            double bestWorth = stepReward + discount * values[best];
            for (int target : graph.neighbors(s)) {
                double worth = stepReward + discount * values[target];
                if (worth > bestWorth) { // only a strictly better move replaces the current one
                    best = target;
                    bestWorth = worth;
                }
            }
            if (best != policy[s]) {
                graph.markEdge(s, policy[s], "idle");
                graph.markEdge(s, best, "tree");
                policy[s] = best;
                changed++;
            }
            graph.markNode(s, "idle");
        }
        return changed;
    }

    /** Alternate evaluation and improvement until no arrow changes. Returns the number of rounds. */
    int solve(int firstMove, double tolerance, int maxSweeps) {
        firstPolicy(firstMove);
        int rounds = 0;
        while (true) {
            rounds++;
            t.set("round", rounds);
            int sweeps = evaluate(tolerance, maxSweeps, rounds == 1);
            if (sweeps == maxSweeps) {
                t.note("The values of this policy stopped at the limit of " + maxSweeps + " sweeps, still changing");
            } else {
                t.note("The values of this policy settled after " + sweeps + " sweeps. Now improve it");
            }
            int changed = improve();
            if (changed == 0) {
                t.note("No arrow changed: the policy is optimal after " + rounds + " rounds");
                return rounds;
            }
            if (changed == 1) {
                t.note("1 arrow changed; work out what the new policy is worth");
            } else {
                t.note(changed + " arrows changed; work out what the new policy is worth");
            }
        }
    }

    /** Follow the arrows from the start until the game ends or a state comes round again. */
    List<Integer> follow(int start) {
        List<Integer> path = new ArrayList<>();
        path.add(start);
        boolean[] seen = new boolean[graph.size()];
        int s = start;
        graph.markNode(s, "path");
        while (chooses(s) && !seen[s]) {
            seen[s] = true;
            graph.markEdge(s, policy[s], "path");
            s = policy[s];
            graph.markNode(s, "path");
            path.add(s);
        }
        if (s == goal) {
            t.note("From the start the policy reaches the goal in " + (path.size() - 1) + " steps");
        } else if (s == pit) {
            t.note("From the start the policy walks into the pit after " + (path.size() - 1)
                    + " steps: every other way costs more");
        } else {
            t.note("From the start the policy goes round in a circle: nothing makes an exit worth reaching");
        }
        return path;
    }

    private static int stateAt(GridWorld world, Json position) {
        return world.state[position.get(0).asInt()][position.get(1).asInt()];
    }

    public static void run(Json input, Tracer t) {
        t.legend("tree", "Policy");
        List<String> cells = new ArrayList<>();
        for (Json row : input.get("world").get("cells").asList()) {
            cells.add(row.asString());
        }
        GridWorld world = new GridWorld(cells);
        int start = stateAt(world, input.get("start"));
        int goal = stateAt(world, input.get("goal"));
        int pit = stateAt(world, input.get("pit"));
        TracedGraph graph = t.graph("world", world.drawing(goal, pit));
        graph.setValue(goal, 1.0);
        graph.markNode(goal, "target");
        graph.setValue(pit, -1.0);
        graph.markNode(pit, "rejected");
        PolicyIteration solver = new PolicyIteration(world, graph, goal, pit, input.get("step_reward").asDouble(),
                input.get("discount").asDouble(), t);
        solver.solve(ARROWS.indexOf(input.get("first_move").asString()), input.get("tolerance").asDouble(),
                input.get("max_sweeps").asInt());
        solver.follow(start);
    }
}

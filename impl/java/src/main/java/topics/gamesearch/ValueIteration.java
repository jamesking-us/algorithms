// Value iteration: find how much every cell of a grid world is worth by repeating one local update.
package topics.gamesearch;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ValueIteration {
    private ValueIteration() {}

    /** A value as a whole number of hundredths, rounded to the nearest: the cells on screen hold integers. */
    private static int hundredths(double value) {
        if (value < 0) {
            return -(int) (-value * 100.0 + 0.5);
        }
        return (int) (value * 100.0 + 0.5);
    }

    /** Apply the Bellman update once to every cell, in place. Returns the largest change it made. */
    private static double sweep(TracedGrid world, double[] values, int goal, int pit, double stepReward, double discount) {
        double largest = 0.0;
        for (int cell = 0; cell < world.size(); cell++) {
            if (cell == goal || cell == pit || world.isWall(world.row(cell), world.col(cell))) {
                continue; // the values of the two exits are given, and a wall has none
            }
            world.markCell(cell, "active");
            int moves = 0;
            double best = 0.0;
            for (int neighbour : world.neighbors(cell)) {
                // A move earns the step reward now and the neighbour's value, discounted, from then on.
                double worth = stepReward + discount * values[neighbour];
                if (moves == 0 || worth > best) {
                    best = worth;
                }
                moves++;
            }
            if (moves > 0) {
                double change = best - values[cell];
                if (change < 0) {
                    change = -change;
                }
                if (change > largest) {
                    largest = change;
                }
                values[cell] = best;
                world.setCell(cell, hundredths(best));
            }
            world.markCell(cell, "idle");
        }
        return largest;
    }

    /**
     * Return the value of every cell: the best total of discounted rewards that can be collected from it.
     *
     * <p>Reaching the goal is worth +1 and falling into the pit -1, and either ends the game. Moves
     * always succeed. The first sweep is shown cell by cell, later ones only by their results.
     */
    public static double[] solve(TracedGrid world, int goal, int pit, double stepReward, double discount,
            double tolerance, int maxSweeps, Tracer t) {
        TracedPlot chart = t.plot("change", List.of("largest change"), "sweep", "largest change");
        double[] values = new double[world.size()];
        values[goal] = 1.0;
        world.setCell(goal, 100);
        world.markCell(goal, "target");
        values[pit] = -1.0;
        world.setCell(pit, -100);
        world.markCell(pit, "rejected");

        int sweeps = 0;
        while (true) {
            double[] before = values.clone();
            double change = sweep(world, values, goal, pit, stepReward, discount);
            sweeps++;
            if (sweeps > 1) {
                t.resume();
                for (int cell = 0; cell < world.size(); cell++) {
                    if (hundredths(values[cell]) != hundredths(before[cell])) {
                        world.setCell(cell, hundredths(values[cell])); // what the sweep changed, unrecorded
                    }
                }
            }
            t.set("sweep", sweeps);
            chart.add("largest change", sweeps, change);
            if (change < tolerance) {
                t.note("The largest change is below the tolerance: the values have settled after " + sweeps + " sweeps");
                break;
            }
            if (sweeps == maxSweeps) {
                t.note("Stopped at the limit of " + maxSweeps + " sweeps: the values were still changing");
                break;
            }
            if (sweeps == 1) {
                t.note("Later sweeps repeat exactly these steps. From here on only the result of each sweep is shown");
            }
            t.pause(); // the next sweep runs, but its steps are not recorded
        }
        return values;
    }

    /** Follow the best move from the start until the game ends. Returns the cells passed through. */
    public static List<Integer> greedyPath(TracedGrid world, double[] values, int start, int goal, int pit, Tracer t) {
        List<Integer> path = new ArrayList<>();
        path.add(start);
        boolean[] onPath = new boolean[world.size()];
        int cell = start;
        while (cell != goal && cell != pit) {
            onPath[cell] = true;
            world.markCell(cell, "path");
            int best = -1;
            for (int neighbour : world.neighbors(cell)) {
                // Every move earns the same step reward, so the best move is to the most valuable neighbour.
                if (best == -1 || values[neighbour] > values[best]) {
                    best = neighbour;
                }
            }
            if (best == -1 || onPath[best]) {
                t.note("The best moves from the start go round in a circle: nothing makes an exit better than wandering");
                return path;
            }
            cell = best;
            path.add(cell);
        }
        int steps = path.size() - 1;
        if (cell == goal) {
            t.note("The best moves from the start reach the goal in " + steps + " steps");
        } else {
            t.note("The best moves from the start end in the pit after " + steps + " steps: every other way costs more");
        }
        return path;
    }

    private static int cellAt(TracedGrid world, Json position) {
        List<Json> at = position.asList();
        return world.cell(at.get(0).asInt(), at.get(1).asInt());
    }

    public static void run(Json input, Tracer t) {
        TracedGrid world = t.grid("world", input.get("world"));
        int start = cellAt(world, input.get("start"));
        int goal = cellAt(world, input.get("goal"));
        int pit = cellAt(world, input.get("pit"));
        double[] values = solve(world, goal, pit, input.get("step_reward").asDouble(), input.get("discount").asDouble(),
                input.get("tolerance").asDouble(), input.get("max_sweeps").asInt(), t);
        greedyPath(world, values, start, goal, pit, t);
    }
}

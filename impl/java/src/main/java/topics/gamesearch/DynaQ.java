// Dyna-Q: Q-learning that also learns a model of the world and practises on it. After every real move the agent
// updates its value of that move (as Q-learning does) and records in its model where the move led and what it
// earned. Then it makes n planning updates: each picks a move it has made before, at random, asks the model what
// happens, and applies the same Q-learning update as if the move had been made again. With n = 0 this is plain
// Q-learning; with more planning, news of the goal spreads back through the maze in fewer real episodes.
//
// The model is only as good as its experience: when the maze changes, the model keeps describing the old maze
// until a real move into the new wall corrects it. Several agents with different n run side by side on the same
// maze; one of them is drawn.
package topics.gamesearch;

import algoviz.Json;
import algoviz.PlotOptions;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class DynaQ {
    private static final List<String> ARROWS = List.of("↑", "→", "↓", "←"); // the model table's column order
    private static final int[] ROW_STEP = {-1, 0, 1, 0};
    private static final int[] COL_STEP = {0, 1, 0, -1};

    private DynaQ() {}

    /** What a move earned and the cell it led to. */
    record Outcome(double reward, int after) {}

    /** A move made in a cell. */
    record Move(int cell, int move) {}

    /**
     * The true world: open cells and walls, some of which can change. A move into a wall or off the grid leaves the
     * agent where it is. Reaching the goal earns 1 and ends the episode; every other move earns 0.
     */
    static final class Maze {
        final TracedGrid grid;
        final int start;
        final int goal;
        final boolean[] closed; // walls that are not walls of the grid itself and may open

        Maze(TracedGrid grid, int start, int goal, List<Integer> closed) {
            this.grid = grid;
            this.start = start;
            this.goal = goal;
            this.closed = new boolean[grid.size()];
            for (int cell : closed) {
                this.closed[cell] = true;
            }
        }

        boolean blocked(int r, int c) {
            if (r < 0 || r >= grid.rows() || c < 0 || c >= grid.cols()) {
                return true;
            }
            return grid.isWall(r, c) || closed[grid.cell(r, c)];
        }

        Outcome step(int cell, int move) {
            int r = grid.row(cell) + ROW_STEP[move];
            int c = grid.col(cell) + COL_STEP[move];
            int after = blocked(r, c) ? cell : grid.cell(r, c);
            return new Outcome(after == goal ? 1.0 : 0.0, after);
        }

        /** The fewest moves from the start to the goal, by breadth-first search. */
        int shortest() {
            int[] distance = new int[grid.size()];
            Arrays.fill(distance, -1);
            distance[start] = 0;
            List<Integer> frontier = new ArrayList<>(List.of(start));
            int head = 0;
            while (head < frontier.size()) {
                int cell = frontier.get(head);
                head++;
                for (int move = 0; move < 4; move++) {
                    int after = step(cell, move).after();
                    if (distance[after] == -1) {
                        distance[after] = distance[cell] + 1;
                        frontier.add(after);
                    }
                }
            }
            return distance[goal];
        }
    }

    /** Q values for every move in every cell, a model of the moves made so far, and its own random numbers. */
    static final class Agent {
        final Maze maze;
        final int planning;
        private final double alpha;
        private final double gamma;
        private final double epsilon;
        private final Prng prng;
        final double[][] q;
        final Outcome[][] model;
        final List<Move> seen = new ArrayList<>(); // the moves in the model, in the order they were first made

        Agent(Maze maze, int planning, double alpha, double gamma, double epsilon, Prng prng) {
            this.maze = maze;
            this.planning = planning;
            this.alpha = alpha;
            this.gamma = gamma;
            this.epsilon = epsilon;
            this.prng = prng;
            this.q = new double[maze.grid.size()][4];
            this.model = new Outcome[maze.grid.size()][4];
        }

        /** The moves with the highest Q value in a cell. */
        List<Integer> greedy(int cell) {
            double best = q[cell][0];
            for (int move = 1; move < 4; move++) {
                best = Math.max(best, q[cell][move]);
            }
            List<Integer> moves = new ArrayList<>();
            for (int move = 0; move < 4; move++) {
                if (q[cell][move] == best) {
                    moves.add(move);
                }
            }
            return moves;
        }

        /** Epsilon-greedy: usually a best move (ties broken at random), sometimes any move. */
        int choose(int cell) {
            if (prng.nextDouble() < epsilon) {
                return prng.nextInt(4);
            }
            List<Integer> best = greedy(cell);
            return best.size() == 1 ? best.get(0) : best.get(prng.nextInt(best.size()));
        }

        /** The Q-learning update towards the reward plus the discounted value of the best next move. */
        void update(int cell, int move, double reward, int after) {
            double future = 0.0;
            if (after != maze.goal) {
                future = q[after][0];
                for (int m = 1; m < 4; m++) {
                    future = Math.max(future, q[after][m]);
                }
            }
            q[cell][move] += alpha * (reward + gamma * future - q[cell][move]);
        }

        /** One real episode from the start, with planning after every move. Returns the number of moves. */
        int episode(int maxSteps) {
            int cell = maze.start;
            int steps = 0;
            while (cell != maze.goal && steps < maxSteps) {
                int move = choose(cell);
                Outcome outcome = maze.step(cell, move);
                update(cell, move, outcome.reward(), outcome.after());
                if (model[cell][move] == null) {
                    seen.add(new Move(cell, move));
                }
                model[cell][move] = outcome;
                for (int i = 0; i < planning; i++) {
                    Move made = seen.get(prng.nextInt(seen.size()));
                    Outcome imagined = model[made.cell()][made.move()];
                    update(made.cell(), made.move(), imagined.reward(), imagined.after());
                }
                cell = outcome.after();
                steps++;
            }
            return steps;
        }
    }

    /**
     * Draws one agent: its greedy move as an arrow in every cell it values, and its model as a table that gains a
     * row for each cell the agent has moved from.
     */
    static final class View {
        private final Agent agent;
        private final TracedGrid grid;
        private final String[] arrows;
        private final int[] rows;
        private final int[][] known; // the destination each model cell shows
        private final TracedGrid table;

        View(Tracer t, Agent agent, boolean showModel) {
            this.agent = agent;
            this.grid = agent.maze.grid;
            this.arrows = new String[grid.size()];
            Arrays.fill(arrows, "");
            this.rows = new int[grid.size()];
            Arrays.fill(rows, -1);
            this.known = new int[grid.size()][4];
            for (int[] destinations : known) {
                Arrays.fill(destinations, -2);
            }
            this.table = showModel ? t.table("model", List.of(), ARROWS) : null;
        }

        private String name(int cell) {
            return grid.row(cell) + "," + grid.col(cell);
        }

        void show() {
            for (int cell = 0; cell < grid.size(); cell++) {
                if (cell == agent.maze.goal || grid.isWall(grid.row(cell), grid.col(cell))) {
                    continue;
                }
                int best = agent.greedy(cell).get(0);
                String arrow = agent.q[cell][best] > 0.0 ? ARROWS.get(best) : "";
                if (!arrow.equals(arrows[cell])) {
                    arrows[cell] = arrow;
                    if (arrow.isEmpty()) {
                        grid.clear(grid.row(cell), grid.col(cell));
                    } else {
                        grid.setText(grid.row(cell), grid.col(cell), arrow);
                    }
                }
            }
            if (table == null) {
                return;
            }
            for (Move made : agent.seen) {
                int cell = made.cell();
                int move = made.move();
                int after = agent.model[cell][move].after();
                if (rows[cell] == -1) {
                    rows[cell] = table.addRow(name(cell));
                }
                if (known[cell][move] != after) {
                    if (known[cell][move] != -2) {
                        table.mark(rows[cell], move, "rejected");
                    }
                    known[cell][move] = after;
                    table.setText(rows[cell], move, after == cell ? "stays" : name(after));
                }
            }
        }
    }

    private static int cellAt(TracedGrid grid, Json position) {
        List<Json> rc = position.asList();
        return grid.cell(rc.get(0).asInt(), rc.get(1).asInt());
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "Goal");
        t.legend("active", "Start");
        t.legend("rejected", "Wall that moves / corrected by experience");
        TracedGrid grid = t.grid("maze", input.get("maze"));
        int start = cellAt(grid, input.get("start"));
        int goal = cellAt(grid, input.get("goal"));
        List<Integer> closed = new ArrayList<>();
        for (Json position : input.get("closed").asList()) {
            closed.add(cellAt(grid, position));
        }
        Maze maze = new Maze(grid, start, goal, closed);
        grid.markCell(start, "active");
        grid.markCell(goal, "target");
        for (int cell : closed) {
            grid.markCell(cell, "rejected");
        }
        int[] plans = input.get("planning").asIntArray();
        long seed = input.get("seed").asLong();
        List<Agent> agents = new ArrayList<>();
        for (int n : plans) {
            agents.add(new Agent(maze, n, input.get("alpha").asDouble(), input.get("gamma").asDouble(),
                    input.get("epsilon").asDouble(), new Prng(seed)));
        }
        int shown = input.get("shown").asInt();
        View view = new View(t, agents.get(shown), plans[shown] > 0);
        List<String> names = new ArrayList<>();
        for (int n : plans) {
            names.add("n = " + n);
        }
        TracedPlot chart = t.plot("steps per episode", names, "episode", "moves", new PlotOptions().logY());
        chart.reference("shortest", maze.shortest());
        t.set("planning n", plans[shown]);
        Json change = input.get("change");
        int episodes = input.get("episodes").asInt();
        int maxSteps = input.get("max_steps").asInt();
        for (int episode = 1; episode <= episodes; episode++) {
            if (!change.isNull() && episode == change.get("episode").asInt()) {
                for (Json position : change.get("close").asList()) {
                    maze.closed[cellAt(grid, position)] = true;
                    grid.markCell(cellAt(grid, position), "rejected");
                }
                for (Json position : change.get("open").asList()) {
                    maze.closed[cellAt(grid, position)] = false;
                    grid.markCell(cellAt(grid, position), "idle");
                }
                chart.reference("shortest", maze.shortest());
                t.note("The maze changes. The agents' models still describe the old maze until real moves correct them");
            }
            t.set("episode", episode);
            for (int a = 0; a < agents.size(); a++) {
                int steps = agents.get(a).episode(maxSteps);
                chart.add(names.get(a), episode, steps);
            }
            view.show();
        }
        for (int a = 0; a < agents.size(); a++) {
            int cell = start;
            boolean[] visited = new boolean[grid.size()];
            int moves = 0;
            while (cell != goal && !visited[cell]) {
                visited[cell] = true;
                cell = maze.step(cell, agents.get(a).greedy(cell).get(0)).after();
                moves++;
            }
            String result = cell == goal ? "reach the goal in " + moves + " moves" : "never reach the goal";
            t.note(names.get(a) + ": following its best moves from the start, it would " + result);
        }
    }
}

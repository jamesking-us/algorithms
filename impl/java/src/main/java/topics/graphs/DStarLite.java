// D* Lite: plan backwards from the goal, then, when a wall appears, repair only the costs that it changed.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPriorityQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class DStarLite {
    static final int INFINITY = 1_000_000; // the cost of a cell with no route to the goal; shown as an empty cell
    static final int SCALE = 100; // a key [k1, k2] goes into the queue as the one number k1 * SCALE + k2 (every k2 here is below 100)

    /** a + b, where anything plus infinity is infinity. */
    static int plus(int a, int b) {
        return a >= INFINITY || b >= INFINITY ? INFINITY : a + b;
    }

    /**
     * The planner. g is a cell's cost to the goal as last worked out; rhs is what its neighbours say it should be.
     *
     * <p>A cell whose two numbers differ is inconsistent and waits in the queue. Search runs from the goal towards
     * the robot, so a cost is the length of the best route from the cell to the goal.
     */
    static final class Planner {
        final TracedGrid grid; // shows g; the search and the robot are drawn here
        final TracedGrid rhsGrid; // shows rhs
        final Tracer t;
        int start; // where the robot is
        final int goal;
        final boolean[] blocked; // walls that appeared after the map was drawn
        final int[] g;
        final int[] rhs;
        final boolean[] queued;
        final int[] queuedKey;
        final TracedPriorityQueue open;
        int km = 0; // how far the robot has moved since the first search: keeps old keys comparable
        int expanded = 0;
        String expandedState = "visited"; // the colour of a cell expanded by this search
        final String[] shown; // each cell's search colour, under the robot's plan
        final boolean[] walked;

        Planner(TracedGrid grid, TracedGrid rhsGrid, Tracer t, int start, int goal, boolean[] blocked) {
            this.grid = grid;
            this.rhsGrid = rhsGrid;
            this.t = t;
            this.start = start;
            this.goal = goal;
            this.blocked = blocked;
            g = new int[grid.size()];
            Arrays.fill(g, INFINITY);
            rhs = new int[grid.size()];
            Arrays.fill(rhs, INFINITY);
            queued = new boolean[grid.size()];
            queuedKey = new int[grid.size()];
            open = t.priorityQueue("open", "g");
            shown = new String[grid.size()];
            Arrays.fill(shown, "idle");
            walked = new boolean[grid.size()];
            setRhs(goal, 0);
            updateVertex(goal);
        }

        // -- costs ------------------------------------------------------------------------------

        /** The Manhattan distance: never more than the true number of steps. */
        int h(int a, int b) {
            return Math.abs(grid.row(a) - grid.row(b)) + Math.abs(grid.col(a) - grid.col(b));
        }

        /** The cost of a step between neighbouring cells: 1, or infinity into or out of a new wall. */
        int cost(int a, int b) {
            return blocked[a] || blocked[b] ? INFINITY : 1;
        }

        /** The queue key [min(g, rhs) + h(robot, s) + km, min(g, rhs)], packed into one number. */
        int key(int s) {
            int m = Math.min(g[s], rhs[s]);
            return (m + h(start, s) + km) * SCALE + m;
        }

        /** rhs as its definition says: the cheapest step to a neighbour plus that neighbour's g. */
        int bestRhs(int s) {
            int n = nextStep(s);
            return n == -1 ? INFINITY : plus(cost(s, n), g[n]);
        }

        // -- what is shown ----------------------------------------------------------------------

        void setG(int s, int value) {
            g[s] = value;
            if (value == INFINITY) {
                grid.clear(grid.row(s), grid.col(s));
            } else {
                grid.setCell(s, value);
            }
        }

        void setRhs(int s, int value) {
            rhs[s] = value;
            if (value == INFINITY) {
                rhsGrid.clear(rhsGrid.row(s), rhsGrid.col(s));
            } else {
                rhsGrid.setCell(s, value);
            }
        }

        /** Colour a cell by what the search did to it, unless the robot, the goal or a new wall is there. */
        void paint(int s, String state) {
            shown[s] = state;
            if (s != start && s != goal && !walked[s] && !blocked[s]) {
                grid.markCell(s, state);
            }
        }

        // -- the algorithm ----------------------------------------------------------------------

        /** Put u in the queue if it is inconsistent, with its current key; forget it if it is not. */
        void updateVertex(int u) {
            if (g[u] != rhs[u]) {
                int k = key(u);
                if (!queued[u] || queuedKey[u] != k) {
                    queued[u] = true;
                    queuedKey[u] = k;
                    open.push(u, k);
                    paint(u, "frontier");
                }
            } else if (queued[u]) {
                queued[u] = false; // its entry stays in the queue, out of date, and is dropped when it comes up
            }
        }

        /** Expand inconsistent cells in key order until the robot's cell is consistent and no key is smaller. */
        void computeShortestPath() {
            expanded = 0;
            while (!open.isEmpty() && (open.minPriority() < key(start) || rhs[start] > g[start])) {
                double kOld = open.minPriority();
                int u = open.pop();
                if (!queued[u] || queuedKey[u] != kOld) {
                    continue; // an out-of-date entry
                }
                int kNew = key(u);
                if (kOld < kNew) {
                    queuedKey[u] = kNew; // the robot has moved since u was queued: queue it again, later
                    open.push(u, kNew);
                } else if (g[u] > rhs[u]) {
                    // Overconsistent: a cheaper route was found. Settle it and tell the neighbours.
                    queued[u] = false;
                    setG(u, rhs[u]);
                    expanded++;
                    paint(u, expandedState);
                    for (int s : grid.neighbors(u)) {
                        int candidate = plus(cost(s, u), g[u]);
                        if (s != goal && candidate < rhs[s]) {
                            setRhs(s, candidate);
                        }
                        updateVertex(s);
                    }
                } else {
                    // Underconsistent: the route u relied on got dearer. Forget g, and recheck whoever relied on u.
                    int gOld = g[u];
                    setG(u, INFINITY);
                    expanded++;
                    paint(u, expandedState);
                    for (int s : grid.neighbors(u)) {
                        if (s != goal && rhs[s] == plus(cost(s, u), gOld)) {
                            setRhs(s, bestRhs(s));
                        }
                        updateVertex(s);
                    }
                    updateVertex(u);
                }
            }
            t.set("expanded", expanded);
        }

        /** A wall appears at b: every step into or out of b now costs infinity. Fix the rhs of the cells this touches. */
        void addWall(int b) {
            int gB = g[b];
            blocked[b] = true;
            grid.markCell(b, "rejected");
            rhsGrid.markCell(b, "rejected");
            for (int s : grid.neighbors(b)) {
                int before = blocked[s] ? INFINITY : 1; // what the step from s into b cost until now
                if (s != goal && rhs[s] == plus(before, gB)) {
                    setRhs(s, bestRhs(s)); // s's best step was into b
                }
                updateVertex(s);
            }
            if (rhs[b] != INFINITY) {
                setRhs(b, INFINITY); // no step out of b is possible any more
            }
            updateVertex(b);
        }

        /** The neighbour with the cheapest step plus cost to the goal, or -1 if every one is infinite. Untraced. */
        int nextStep(int s) {
            int r = grid.row(s), c = grid.col(s);
            int best = -1, bestCost = INFINITY;
            int[][] around = {{r - 1, c}, {r, c + 1}, {r + 1, c}, {r, c - 1}};
            for (int[] cell : around) {
                int nr = cell[0], nc = cell[1];
                if (nr >= 0 && nr < grid.rows() && nc >= 0 && nc < grid.cols() && !grid.isWall(nr, nc)) {
                    int n = grid.cell(nr, nc);
                    int through = plus(cost(s, n), g[n]);
                    if (through < bestCost) {
                        best = n;
                        bestCost = through;
                    }
                }
            }
            return best;
        }

        /** The cells from the robot to the goal, always taking the next step. */
        List<Integer> plan() {
            List<Integer> cells = new ArrayList<>();
            cells.add(start);
            while (cells.get(cells.size() - 1) != goal) {
                cells.add(nextStep(cells.get(cells.size() - 1)));
            }
            return cells;
        }

        /** Draw the robot's plan, or with state null put back the search colours under it. */
        void showPlan(List<Integer> cells, String state) {
            for (int s : cells) {
                if (s != start && s != goal && !walked[s]) {
                    grid.markCell(s, state != null ? state : shown[s]);
                }
            }
        }
    }

    /** How many cells a new search on the changed map would expand. Run without recording. */
    static int fromScratch(TracedGrid grid, TracedGrid rhsGrid, Tracer t, int start, int goal, boolean[] blocked) {
        t.pause();
        Planner planner = new Planner(grid, rhsGrid, t, start, goal, blocked.clone());
        planner.computeShortestPath();
        t.resume();
        return planner.expanded;
    }

    /**
     * Move a robot from start to goal, replanning when new walls appear. Returns the cells it walked through.
     *
     * <p>{@code changes} lists, for a number of moves, the cells that become walls once the robot has made that many.
     */
    public static List<Integer> dStarLite(TracedGrid grid, TracedGrid rhsGrid, Tracer t, int start, int goal,
            List<Integer> afters, List<List<Integer>> changes) {
        Planner planner = new Planner(grid, rhsGrid, t, start, goal, new boolean[grid.size()]);
        grid.markCell(goal, "target");
        rhsGrid.markCell(goal, "target");
        grid.markCell(start, "pivot");
        planner.computeShortestPath();
        List<Integer> planned = planner.rhs[start] != INFINITY ? planner.plan() : new ArrayList<>();
        planner.showPlan(planned, "path");
        List<Integer> walked = new ArrayList<>();
        walked.add(start);
        int last = start;
        int moves = 0;
        while (planner.start != goal) {
            if (planner.rhs[planner.start] == INFINITY) {
                t.note("rhs of the robot's cell is infinite: no route to the goal is left");
                break;
            }
            int step = planner.nextStep(planner.start);
            planner.walked[planner.start] = true;
            grid.markCell(planner.start, "done");
            planner.start = step;
            grid.markCell(step, "pivot");
            walked.add(step);
            moves++;
            t.set("moves", moves);
            List<Integer> newWalls = new ArrayList<>();
            for (int k = 0; k < changes.size(); k++) {
                if (afters.get(k) == moves) {
                    newWalls.addAll(changes.get(k));
                }
            }
            if (newWalls.isEmpty() || step == goal) {
                continue;
            }
            t.note("The robot sees new walls: every step into one now costs infinity. Repair the plan instead of starting again");
            planner.showPlan(planned, null);
            planner.km += planner.h(last, planner.start);
            last = planner.start;
            t.set("km", planner.km);
            for (int b : newWalls) {
                if (b != planner.start && b != goal && !planner.blocked[b] && !grid.isWall(grid.row(b), grid.col(b))) {
                    planner.addWall(b);
                }
            }
            planner.expandedState = "tree";
            planner.computeShortestPath();
            int fresh = fromScratch(grid, rhsGrid, t, planner.start, goal, planner.blocked);
            t.note("Cells expanded to repair the plan: " + planner.expanded + ". A new search from scratch would expand " + fresh);
            planned = planner.rhs[planner.start] != INFINITY ? planner.plan() : new ArrayList<>();
            planner.showPlan(planned, "path");
        }
        return walked;
    }

    public static void run(Json input, Tracer t) {
        t.legend("pivot", "Robot");
        t.legend("done", "Walked");
        t.legend("rejected", "New wall");
        t.legend("visited", "Expanded");
        t.legend("tree", "Repaired");
        TracedGrid grid = t.grid("g", input.get("grid"));
        TracedGrid rhsGrid = t.grid("rhs", input.get("grid"));
        List<Integer> afters = new ArrayList<>();
        List<List<Integer>> changes = new ArrayList<>();
        for (Json change : input.get("changes").asList()) {
            afters.add(change.get("after").asInt());
            List<Integer> cells = new ArrayList<>();
            for (Json wall : change.get("walls").asList()) {
                cells.add(grid.cell(wall.get(0).asInt(), wall.get(1).asInt()));
            }
            changes.add(cells);
        }
        Json start = input.get("start");
        Json goal = input.get("goal");
        dStarLite(grid, rhsGrid, t, grid.cell(start.get(0).asInt(), start.get(1).asInt()),
                grid.cell(goal.get(0).asInt(), goal.get(1).asInt()), afters, changes);
    }
}

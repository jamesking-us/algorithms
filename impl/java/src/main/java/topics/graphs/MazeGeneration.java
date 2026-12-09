// Maze generation: carve a perfect maze out of solid rock, by random depth-first search or by Prim's algorithm.
//
// Rooms are the cells on odd rows and odd columns. The cell between two neighbouring rooms is
// the wall that separates them, and carving it joins the two rooms. Every other cell stays rock.
package topics.graphs;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedStack;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class MazeGeneration {
    private MazeGeneration() {}

    /** The rooms above, right of, below and left of this one: two cells away, inside the border. */
    private static List<Integer> roomsNextTo(TracedGrid maze, int room) {
        int r = maze.row(room);
        int c = maze.col(room);
        int[][] steps = {{r - 2, c}, {r, c + 2}, {r + 2, c}, {r, c - 2}};
        List<Integer> rooms = new ArrayList<>();
        for (int[] step : steps) {
            if (0 < step[0] && step[0] < maze.rows() - 1 && 0 < step[1] && step[1] < maze.cols() - 1) {
                rooms.add(maze.cell(step[0], step[1]));
            }
        }
        return rooms;
    }

    /** The cell halfway between two neighbouring rooms. */
    private static int wallBetween(int a, int b) {
        return (a + b) / 2;
    }

    /**
     * Random depth-first search: dig into a random unvisited neighbour; at a dead end, back up.
     * Returns, for every cell, whether it has been carved open.
     */
    public static boolean[] carveByBacktracking(TracedGrid maze, Tracer t, Prng prng) {
        boolean[] openCell = new boolean[maze.size()];
        TracedStack stack = t.stack("stack", "maze");
        int start = maze.cell(1, 1);
        openCell[start] = true;
        maze.markCell(start, "frontier");
        stack.push(start);

        while (!stack.isEmpty()) {
            int room = stack.top();
            List<Integer> unvisited = new ArrayList<>();
            for (int other : roomsNextTo(maze, room)) {
                if (!openCell[other]) {
                    unvisited.add(other);
                }
            }
            if (!unvisited.isEmpty()) {
                int other = unvisited.get(prng.nextInt(unvisited.size()));
                int wall = wallBetween(room, other);
                openCell[wall] = true;
                maze.markCell(wall, "frontier");
                openCell[other] = true;
                maze.markCell(other, "frontier");
                stack.push(other);
            } else {
                stack.pop(); // a dead end: nothing new to reach from here
                maze.markCell(room, "visited");
                if (!stack.isEmpty()) {
                    maze.markCell(wallBetween(room, stack.top()), "visited");
                }
            }
        }
        return openCell;
    }

    /** A wall on the edge of the maze, and the room behind it. */
    private record Candidate(int wall, int room) {}

    /** Prim: take a room into the maze, and note each wall that now separates the maze from rock. */
    private static void addRoom(TracedGrid maze, int room, boolean[] openCell, List<Candidate> candidates) {
        openCell[room] = true;
        maze.markCell(room, "visited");
        for (int other : roomsNextTo(maze, room)) {
            if (!openCell[other]) {
                int wall = wallBetween(room, other);
                maze.markCell(wall, "frontier");
                candidates.add(new Candidate(wall, other));
            }
        }
    }

    /**
     * Randomised Prim: keep every wall between the maze and the rock outside it, and open a random one.
     * Returns, for every cell, whether it has been carved open.
     */
    public static boolean[] carveByPrim(TracedGrid maze, Prng prng) {
        boolean[] openCell = new boolean[maze.size()];
        List<Candidate> candidates = new ArrayList<>(); // every wall on the edge of the maze

        addRoom(maze, maze.cell(1, 1), openCell, candidates);
        while (!candidates.isEmpty()) {
            int k = prng.nextInt(candidates.size());
            Candidate chosen = candidates.get(k);
            candidates.set(k, candidates.get(candidates.size() - 1)); // remove entry k: move the last one into its place
            candidates.remove(candidates.size() - 1);
            if (openCell[chosen.room()]) {
                maze.markCell(chosen.wall(), "rejected"); // the room behind it has joined since: opening this would make a loop
            } else {
                openCell[chosen.wall()] = true;
                maze.markCell(chosen.wall(), "visited");
                addRoom(maze, chosen.room(), openCell, candidates);
            }
        }
        return openCell;
    }

    /** Rooms with exactly one way out. */
    public static int countDeadEnds(TracedGrid maze, boolean[] openCell) {
        int deadEnds = 0;
        for (int r = 1; r < maze.rows() - 1; r += 2) {
            for (int c = 1; c < maze.cols() - 1; c += 2) {
                int[] walls = {maze.cell(r - 1, c), maze.cell(r, c + 1), maze.cell(r + 1, c), maze.cell(r, c - 1)};
                int exits = 0;
                for (int wall : walls) {
                    if (openCell[wall]) {
                        exits++;
                    }
                }
                if (exits == 1) {
                    deadEnds++;
                }
            }
        }
        return deadEnds;
    }

    public static void run(Json input, Tracer t) {
        TracedGrid maze = t.grid("maze", input.get("grid"));
        Prng prng = new Prng(input.get("seed").asLong());
        boolean[] openCell = input.get("algorithm").asString().equals("prim")
                ? carveByPrim(maze, prng)
                : carveByBacktracking(maze, t, prng);
        int rooms = (maze.rows() / 2) * (maze.cols() / 2);
        int opened = 0;
        for (boolean open : openCell) {
            if (open) {
                opened++;
            }
        }
        t.set("rooms", rooms);
        t.set("walls opened", opened - rooms);
        t.set("dead ends", countDeadEnds(maze, openCell));
    }
}

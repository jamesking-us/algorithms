// Maze generation: carve a perfect maze out of solid rock, by random depth-first search or by Prim's algorithm.
//
// Rooms are the cells on odd rows and odd columns. The cell between two neighbouring rooms is
// the wall that separates them, and carving it joins the two rooms. Every other cell stays rock.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class MazeGeneration
{
    /// <summary>The rooms above, right of, below and left of this one: two cells away, inside the border.</summary>
    private static List<int> RoomsNextTo(TracedGrid maze, int room)
    {
        int r = maze.Row(room), c = maze.Col(room);
        (int Row, int Col)[] steps = [(r - 2, c), (r, c + 2), (r + 2, c), (r, c - 2)];
        var rooms = new List<int>();
        foreach (var (nr, nc) in steps)
        {
            if (0 < nr && nr < maze.Rows - 1 && 0 < nc && nc < maze.Cols - 1)
            {
                rooms.Add(maze.Cell(nr, nc));
            }
        }
        return rooms;
    }

    /// <summary>The cell halfway between two neighbouring rooms.</summary>
    private static int WallBetween(int a, int b) => (a + b) / 2;

    /// <summary>
    /// Random depth-first search: dig into a random unvisited neighbour; at a dead end, back up.
    /// Returns, for every cell, whether it has been carved open.
    /// </summary>
    public static bool[] CarveByBacktracking(TracedGrid maze, Tracer t, Prng prng)
    {
        bool[] openCell = new bool[maze.Size];
        TracedStack stack = t.Stack("stack", of: "maze");
        int start = maze.Cell(1, 1);
        openCell[start] = true;
        maze.MarkCell(start, "frontier");
        stack.Push(start);

        while (!stack.IsEmpty)
        {
            int room = stack.Top;
            List<int> unvisited = RoomsNextTo(maze, room).Where(other => !openCell[other]).ToList();
            if (unvisited.Count > 0)
            {
                int other = unvisited[prng.NextInt(unvisited.Count)];
                int wall = WallBetween(room, other);
                openCell[wall] = true;
                maze.MarkCell(wall, "frontier");
                openCell[other] = true;
                maze.MarkCell(other, "frontier");
                stack.Push(other);
            }
            else
            {
                stack.Pop(); // a dead end: nothing new to reach from here
                maze.MarkCell(room, "visited");
                if (!stack.IsEmpty)
                {
                    maze.MarkCell(WallBetween(room, stack.Top), "visited");
                }
            }
        }
        return openCell;
    }

    /// <summary>Prim: take a room into the maze, and note each wall that now separates the maze from rock.</summary>
    private static void AddRoom(TracedGrid maze, int room, bool[] openCell, List<(int Wall, int Room)> candidates)
    {
        openCell[room] = true;
        maze.MarkCell(room, "visited");
        foreach (int other in RoomsNextTo(maze, room))
        {
            if (!openCell[other])
            {
                int wall = WallBetween(room, other);
                maze.MarkCell(wall, "frontier");
                candidates.Add((wall, other));
            }
        }
    }

    /// <summary>
    /// Randomised Prim: keep every wall between the maze and the rock outside it, and open a random one.
    /// Returns, for every cell, whether it has been carved open.
    /// </summary>
    public static bool[] CarveByPrim(TracedGrid maze, Prng prng)
    {
        bool[] openCell = new bool[maze.Size];
        var candidates = new List<(int Wall, int Room)>(); // (wall, the room behind it), for every wall on the edge of the maze

        AddRoom(maze, maze.Cell(1, 1), openCell, candidates);
        while (candidates.Count > 0)
        {
            int k = prng.NextInt(candidates.Count);
            var (wall, room) = candidates[k];
            candidates[k] = candidates[^1]; // remove entry k: move the last one into its place
            candidates.RemoveAt(candidates.Count - 1);
            if (openCell[room])
            {
                maze.MarkCell(wall, "rejected"); // the room behind it has joined since: opening this would make a loop
            }
            else
            {
                openCell[wall] = true;
                maze.MarkCell(wall, "visited");
                AddRoom(maze, room, openCell, candidates);
            }
        }
        return openCell;
    }

    /// <summary>Rooms with exactly one way out.</summary>
    public static int CountDeadEnds(TracedGrid maze, bool[] openCell)
    {
        int deadEnds = 0;
        for (int r = 1; r < maze.Rows - 1; r += 2)
        {
            for (int c = 1; c < maze.Cols - 1; c += 2)
            {
                int[] walls = [maze.Cell(r - 1, c), maze.Cell(r, c + 1), maze.Cell(r + 1, c), maze.Cell(r, c - 1)];
                if (walls.Count(wall => openCell[wall]) == 1)
                {
                    deadEnds++;
                }
            }
        }
        return deadEnds;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGrid maze = t.Grid("maze", input.GetProperty("grid"));
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        bool[] openCell = input.GetProperty("algorithm").GetString() == "prim"
            ? CarveByPrim(maze, prng)
            : CarveByBacktracking(maze, t, prng);
        int rooms = (maze.Rows / 2) * (maze.Cols / 2);
        t.Set("rooms", rooms);
        t.Set("walls opened", openCell.Count(open => open) - rooms);
        t.Set("dead ends", CountDeadEnds(maze, openCell));
    }
}

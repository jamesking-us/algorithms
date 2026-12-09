## The idea

Start with solid rock and dig. The grid on screen begins dark: every tile is rock. The tiles
on odd rows and odd columns are the **rooms**. The tile between two neighbouring rooms is
the **wall** that separates them, and opening it joins the two. The remaining tiles, the
corners between four rooms and the outer border, are never touched. A tile lights up when it
is carved open.

The **recursive backtracker** is depth-first search with a random choice at each step:

1. Stand in a room. Look at the rooms next to it that are still rock.
2. If there are any, pick one at random, knock through the wall to it and step in.
3. If there are none, it is a dead end: step back to the room you came from and try again
   from there.

It ends when it has backed all the way out of the first room. The rooms on the way from the
start to where the digger stands are kept on a stack, shown under the picture, and are
yellow on the grid. A room turns blue when the digger leaves it for the last time.
**Backtracker, 4 by 6 rooms** is small enough to follow step by step; **Backtracker, 6 by 9
rooms** shows the long corridors better.

**Prim, 6 by 9 rooms: a different texture** grows the maze another way, on the same grid
with the same random seed. It keeps every wall that has the maze on one side, shown yellow,
and repeatedly picks one of them at random. If the room behind it is still rock, the wall
is opened and the room joins the maze. If that room has joined in the meantime, the wall is
left standing and turns grey.

## Why it works

Think of the rooms as the nodes of a graph and the walls as its edges. Both methods open a
wall only to reach a room that is not yet part of the maze. Two things follow.

- **No loops.** A loop would need a wall opened between two rooms that were both already in
  the maze, and neither method ever does that.
- **Nothing left out.** The backtracker only leaves a room for good when every room next to
  it has been visited, and Prim's method only stops when no wall has rock behind it. Every
  room is next to some other room, so every room is reached.

A connected graph with no loops is a **tree**, and this one contains every room: a
**spanning tree** of the grid. In a tree there is exactly one route between any two nodes.
Two routes would make a loop; no route would mean it is not connected. That is what makes
the maze "perfect": any room can be the entrance and any other the exit, and the solution
is unique.

A tree on `n` nodes has `n - 1` edges. The Variables panel checks it at the end: in the 6 by
9 mazes, 54 rooms and 53 walls opened.

## Cost

Both methods handle each room once and each wall a constant number of times: `O(n)` time for
`n` rooms. The backtracker's stack can hold every room at once if the maze happens to be one
long corridor, so `O(n)` space. Prim's method keeps a list of candidate walls, also `O(n)`,
and removes a random entry in constant time by moving the last entry into the gap.

The same random seed gives the same maze every time, in every language, because all the
random choices come from one generator used in the same order.

## Pitfalls

- **Real recursion.** Written as a recursive function, the backtracker recurses once per
  room along a corridor. A 300 by 300 maze can go 90,000 calls deep and overflow the call
  stack, which is why this version keeps its own stack.
- **Marking a room late.** A room must be marked as part of the maze when it is entered,
  not when it is left. Otherwise a later step can dig into it again and make a loop.
- **The texture is not neutral.** Compare the two 6 by 9 inputs. The backtracker digs as far
  as it can before turning back, which gives long winding corridors and few dead ends: 6
  here. Prim's method grows outwards from the start like a crystal, with short branches
  everywhere: 17 dead ends. Neither picks uniformly among all possible mazes; Wilson's
  algorithm does, at a higher cost.
- **Even dimensions.** With this encoding the grid must have an odd number of rows and
  columns, so that there is rock on every side of every room.
- **Removing from the middle of a list.** Deleting a random candidate by shifting the rest
  of the list makes Prim's method quadratic.

## In practice

Game levels, puzzle books and test cases for pathfinding are generated this way, usually
with the backtracker because long corridors are more fun to solve. Opening a few extra walls
afterwards makes loops, so that there is more than one route. Any spanning-tree algorithm
makes a perfect maze if its choices are randomised: Kruskal's with the walls shuffled joins
scattered fragments, and gives yet another texture. The reverse view is useful too. A maze
solver is graph search on this tree, and because it is a tree, depth-first search with
backtracking, which is to say keeping one hand on the wall, always finds the way.

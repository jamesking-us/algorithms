## The idea

An ant sits on a grid of white cells, facing up. At every step it follows two rules:

1. On a white cell, turn right; on a black cell, turn left.
2. Flip the colour of the cell, then step forward one cell.

On screen the ant's cell is orange, black cells are green and white cells are dark. The
Variables panel shows the ant's heading and the number of steps taken.

**The first 80 steps, one at a time** shows every step. The ant draws small symmetric
shapes and keeps returning to cells it has flipped before. **Five hundred steps: symmetry,
then chaos** shows the first 12 steps in full and then, as the note says, the board every
12 steps: the pattern stays roughly symmetric for a few hundred steps and then turns into
an irregular blob. **Two black cells: a highway after 162 steps** starts with two black
cells three rows below the ant. After 162 steps of disorder the ant settles into a cycle of 104
steps that moves it two cells up and two cells left each time, laying a diagonal strip, the
"highway", behind it. It runs off the top-left of the board after 384 steps.

## Why it works

There is no goal to reach, so "works" means the simulation is faithful to the rules: the
turn is decided by the colour *before* the flip, and the step is taken in the *new*
heading. The headings are kept as a number from 0 to 3 (up, right, down, left); a right turn
adds 1 and a left turn adds 3, both modulo 4, so that the number never goes negative.

Two facts are known about the ant. It never stays inside a bounded region: the Cohen-Kung
theorem shows that its path is unbounded whatever the starting colours. And starting from
an all-white board, it builds a highway after about 10,000 steps. Every finite starting
configuration that has been tried ends in a highway, but nobody has proved that this always
happens. **Two black cells: a highway after 162 steps** uses a lucky start to reach that stage in a few hundred
steps, which fits on a small board.

## Cost

Each step does a constant amount of work, so `t` steps take `O(t)` time. The board needs
one bit per cell. On an unbounded plane the ant visits only `O(t)` cells, so a hash set of
black cells, or a grid that grows when the ant reaches its edge, keeps memory proportional
to the cells actually touched.

## Pitfalls

- **Turn, flip, move, in that order.** Flipping before reading the colour, or stepping
  before turning, gives a different ant.
- **Coordinates.** On screen, rows grow downwards, so "up" is row − 1. Mixing that with
  the mathematician's y-up convention mirrors every turn.
- **The edge of the world.** A finite board must either stop the ant at the edge, as here,
  or wrap around. A wrapped board lets the highway run into its own trail, which destroys
  it.
- **Watching long runs.** Ten thousand steps cannot be shown one at a time. This trace
  records the first steps in full and then redraws only the cells that changed since the
  last picture, which is why the board jumps in the later parts of the long inputs.

## In practice

Langton's ant is a two-state *turmite*, a Turing machine whose tape is the plane. Changing
the rule string (for example "right, left, right" for three colours) gives ants that build
symmetric patterns, spirals or squares that fill the plane, and the ant has been shown to
be capable of universal computation. It is a standard demonstration that very simple local
rules can produce behaviour that is easy to observe and very hard to predict, the same
lesson as the Game of Life and rule 110.

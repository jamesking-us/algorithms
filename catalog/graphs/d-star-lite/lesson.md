## The idea

A robot is sent to a goal across a map it only partly knows. It plans a route, starts
walking, and then its sensors see a wall that was not on the map. It needs a new route
from where it now stands. Searching again from scratch would work, but most of the old
search is still valid: one new wall changes the costs of only some cells. **D* Lite**
repairs exactly those costs and leaves the rest alone.

Two choices make that possible. First, the search runs **backwards**, from the goal to the
robot. A cell's cost is then the length of its best route *to the goal*, which does not
change when the robot moves; only the walls change it. Second, each cell keeps two numbers:

- `g`, its cost to the goal as last worked out, shown in the grid **g**, and
- `rhs`, what its neighbours say that cost should be: the cheapest step to a neighbour
  plus that neighbour's `g`. It is shown in the grid **rhs**. The goal's `rhs` is 0.

A cell whose two numbers agree is **consistent**. A cell where they differ waits in the
queue `open` until the search gets to it. An empty square means infinity: no known route.

On screen the robot is pink and the goal purple. A cell entering the queue turns yellow
and a cell the first search expands turns blue. The robot's planned route is drawn in red,
and the cells it has walked through turn green. When new walls appear they turn grey, and
the cells expanded to repair the plan turn light blue. Here a step goes to one of the four
neighbours and costs 1.

## Why it works

The search is A*, run from the goal, with `rhs` doing the work of the relaxation step.
When a cell comes off the queue there are two cases.

- **Overconsistent**, `g > rhs`: a cheaper route has been found. Set `g` to `rhs`, and
  offer every neighbour a route through this cell.
- **Underconsistent**, `g < rhs`: the route this cell relied on got dearer. Set `g` to
  infinity, recompute `rhs` for every neighbour that relied on this cell, and queue the
  cell again so that it gets its new, higher cost later.

The first search only meets the first case, and is then ordinary A*. A new wall makes
every step into it cost infinity. The neighbours that stepped into it get a new `rhs`, and
those that change become inconsistent and enter the queue. From there the
underconsistent cases spread the bad news backwards along the routes that used the wall,
and the overconsistent cases spread the new, slightly longer routes. Cells whose route
never touched the wall are never looked at.

The queue order is what keeps this correct. A cell's key has two parts:
`k1 = min(g, rhs) + h(robot, cell) + km` and `k2 = min(g, rhs)`, where `h` is the
Manhattan distance. Cells are taken in order of `k1`, and of `k2` on a tie. The queue on
screen shows each key packed into one number, `100 · k1 + k2`. The goal enters with 700
in **A wall appears in front of the robot**: it is 7 steps from the robot and 0 from
itself.

The estimate `h` is measured to the robot, and the robot moves. Rather than recompute
every key in the queue, D* Lite adds the distance the robot has moved to `km`, shown on
screen, and uses it in all new keys. Old keys are now too small, but never too large, so
when one comes off the queue its key is recomputed and, if it has grown, the cell goes
back in. The search stops as soon as the robot's own cell is consistent and nothing in
the queue has a smaller key: at that point the robot's `g` is its true cost, and following
the cheapest `g` from neighbour to neighbour leads to the goal.

## Cost

The first search costs what A* costs, `O(V log V)` on a grid. A repair can cost as much as
that again, but is usually far less. The last note of each input compares the repair with
a new search on the changed map:

| Input | First search | Repair | New search |
| --- | --- | --- | --- |
| **A wall appears in front of the robot** | 24 | 1 | 20 |
| **A corridor is blocked** | 17 | 3 | 12 |
| **A wall appears beside the goal** | 6 | 15 | 11 |
| **The only gap closes** | 15 | 9 | 12 |

In **A wall appears in front of the robot** the new wall lands on the planned route, right
in front of the robot, but stepping down first and then right reaches the same route just
as quickly. One cell is expanded and the robot walks on.
In **A corridor is blocked** the plan ran up through the middle corridor; once it is
closed, the route along the bottom edge and up the right side is just as short, and three
cells settle the matter.

The space is `O(V)`: two numbers per cell and the queue.

## Pitfalls

- **Changes near the goal.** **A wall appears beside the goal** is the bad case. The search
  starts at the goal, so almost every cell's cost runs through the cells that became walls.
  Each of those cells is first raised to infinity and later lowered again, and the repair
  expands 15 cells where a new search needs 11. D* Lite pays off when changes happen near
  the robot, which is where a robot's sensors see them.
- **Searching forwards.** With the search running from the robot, every step the robot
  takes moves the root of the search and invalidates everything. The backwards search is
  what makes repair possible.
- **Forgetting `km`.** Without it, keys queued before the robot moved are compared with
  keys computed after, and cells come off the queue in the wrong order.
- **Infinity plus one.** A step into a cell with no route must still cost infinity. With a
  large number standing in for infinity, adding to it must not produce a finite cost.
- **No route left.** In **The only gap closes**, the single opening in the wall closes. The
  repair ends with the robot's `rhs` at infinity, and the robot must stop rather than
  follow a step to nowhere.
- **Duplicate entries.** This version does not delete a cell from the middle of the queue;
  it pushes a new entry and drops old ones when they come up. The entry has to be checked
  against the cell's current key before it is used.

## In practice

D* and its successors were developed for robots driving across unknown terrain, and
D* Lite, published by Koenig and Likhachev in 2002, became the usual choice because it is
simpler than the original D* and at least as fast. It was used on Mars rover prototypes
and in many planners for mobile robots, and it suits games where the map changes while
units move.

It shares its core with Lifelong Planning A*, which repairs a search when costs change
but keeps a fixed start. Field D* lets the path cross cells at any angle; Anytime D*
returns a quick, slightly worse route first and refines it while time allows.

When the map rarely changes, or the changes are far from the robot, a fresh A* search is
often as fast and much simpler. Compare this topic with A*, which is the first search here
seen from the other end.

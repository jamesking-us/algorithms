## The idea

Each cell of the grid holds some grains of sand, the number shown on it. Grains are dropped
one at a time. A cell that reaches four grains is unstable and **topples**: it loses four
grains and each of its four neighbours gains one. A neighbour may reach four in turn and
topple too, so a single grain can set off a chain of topplings, an *avalanche*. A grain
pushed over the edge of the grid falls off and is gone. When no cell holds four or more,
the pile is stable again and the next grain is dropped.

On screen the colours follow the number of grains: light blue for one, green for two,
yellow for three, red for a cell that has reached four and is waiting to topple. The
**unstable** queue holds those cells, and each toppling takes the cell at the front. The
chart plots every avalanche: which grain set it off and how many topplings it took.

**Twenty grains on the centre: the first topplings** shows every step. The centre topples
for the first time on grain 4, handing one grain to each neighbour; on grain 16 the
neighbours have three each, so the centre's toppling sets off four more and then the
centre again: six topplings. **Two hundred grains on the centre: a symmetric pattern**
shows the first eight grains in full, then skips ahead and redraws only the cells that
changed every 48 grains. The avalanches grow as the pile spreads (the largest, set off by
grain 176, takes 133 topplings), no grain reaches the edge, and the pile keeps the
four-fold symmetry of the grid. **Random grains on a random pile: avalanches of every
size** starts from random heights of 0 to 3 and drops grains on random cells. Most grains
topple nothing; 14 of the 48 set off avalanches of between 1 and 8 topplings, and 24
grains end up over the edge.

## Why it works

The pile is called *abelian* because the order of topplings does not matter. If two cells
are unstable, toppling one only adds grains to the other, so the other is still unstable
and can still topple; the two topplings commute, like additions. Dhar proved that from
any starting pile, every order of toppling unstable cells reaches the same stable pile
with the same number of topplings at every cell. That is why the code may use a simple
first-in, first-out queue of unstable cells, and why the tests can check it against a
version that topples every unstable cell at once.

Every avalanche ends, because the grid has an edge. Grains only leave through the edge,
and a toppling near the middle moves grains outward on average, so an avalanche that went
on forever would have to keep finding new grains, which a finite pile does not have.

The code keeps one invariant to make the queue right: a cell is in the queue exactly when
it holds four or more. It is pushed when it reaches exactly four, and after a toppling it
goes back in only if it still holds four or more.

## Cost

A toppling costs `O(1)`. How many topplings a grain causes depends on the pile: zero for
most grains, sometimes the whole grid. On an `n`-cell grid that has been fed random grains
for a long time, the average avalanche takes `O(n)` topplings, because every grain added
must eventually walk to the edge, and a single avalanche can take up to `O(n²)`. The
memory is the grid and the queue, `O(n)`. The two-hundred-grain run needs 758
topplings; skipping ahead hides them but does not save them.

## Pitfalls

- **Toppling as you scan.** Scanning the grid and toppling cells as they are found works,
  but a cell already passed can become unstable again; a queue or a repeated scan until
  nothing changes is needed. The abelian property is what makes either order correct.
- **Pushing a cell twice.** A cell that gains grains while it is already waiting in the
  queue must not be pushed again, or it will be toppled once too often and go negative.
  Pushing only when the count reaches exactly four avoids it.
- **Edges.** Grains that leave the grid must be dropped, not wrapped around; on a torus
  with no sink nothing ever leaves and a full enough pile topples forever.
- **Skipping ahead.** While nothing is recorded the pile still changes. The code keeps a
  copy of what is on screen and redraws only the cells that differ.

## In practice

Bak, Tang and Wiesenfeld introduced the sandpile in 1987 as the first model of
*self-organised criticality*: dropped on at random, the pile drives itself to a state in
which avalanches of every size occur, with sizes following a power law, without anyone
tuning a parameter. The same idea has been used to think about earthquakes, forest fires
and neuronal avalanches. Mathematicians study the sandpile group and the striking fractal
patterns that a large pile at the centre forms; in graph theory the same rules are called
*chip-firing*, and they connect to spanning trees, the Tutte polynomial and the Riemann-Roch
theorem for graphs.

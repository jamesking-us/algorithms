## The idea

Take an `n` by `n` grid of sites, all blocked. Open them one at a time in random order.
Water poured on the top can flow into an open site in the top row and from there into any
open site next to a full one, above, below, left or right. Sooner or later a path of open
sites joins the top edge to the bottom edge and the water gets through: the system
*percolates*. The question is how many sites have to be open by then.

On screen the row above the grid is the reservoir (blue) and the row below is the bottom
edge (pink). An open site that water has not reached is yellow; a full site is blue. The
moment the system percolates, the bottom row fills, the Variables panel shows the fraction
of sites that were open, and a note says how many.

**8 by 8: percolates near 59%** and **12 by 12: percolates near 59%** open 38 of 64 and 85
of 144 sites. **10 by 10: an unlucky order, 83%** needs 83 of 100 sites, and **10 by 10: a
lucky order, 33%** only 33. On large grids the fraction is almost always very close to
0.5927, the *percolation threshold* of the square lattice; on small grids, as the last two
inputs show, luck still matters a lot.

## Why it works

The question "is some top site connected to some bottom site?" is a connectivity question,
and union-find answers connectivity questions quickly. Every site is an element. Opening a
site unites it with each open neighbour. Two extra elements do the rest: a *virtual top*,
united with every open site in the first row, and a *virtual bottom*, united with every
open site in the last row. Then the system percolates exactly when the virtual top and the
virtual bottom are in the same set: a chain of unions between them is a chain of open
neighbouring sites from the top row to the bottom row, and the reverse is also true. One
`find` on each answers the question, instead of a search across the whole grid after every
opening. The reservoir and the bottom row on screen stand for those two virtual elements.

The same sets say which sites are full: a site is full exactly when it is in the virtual
top's set. When a newly opened site joins that set, the program lets the water run on from
it into the open sites it has just connected, which is why several sites can turn blue
after one opening.

## Cost

Opening a site costs at most four unions and a few finds. With union by size and path
compression each costs `O(α(n²))` amortised, where `α` is the inverse Ackermann function,
less than 5 for any grid that fits in memory. Opening all `n²` sites therefore costs
`O(n² α(n²))`. Without the virtual sites, checking for percolation after each opening would
take a search of `O(n²)`, and `O(n⁴)` in all. Each site becomes full only once, so the
water filling adds `O(n²)` in total.

## Pitfalls

- **Backwash.** If the simulation carries on after the system percolates, the virtual
  bottom joins the top's set, and every open site connected to the bottom row now looks
  full even if water could not reach it from the top. Stopping at the first percolation, as
  here, avoids it; otherwise keep a second union-find without the virtual bottom to decide
  fullness.
- **The `n = 1` case.** A single site is in both the top and the bottom row; it must be
  united with both virtual sites.
- **Diagonals.** Water does not flow between sites that only touch at a corner. Using eight
  neighbours gives a different model with a different threshold.

## In practice

Estimating the percolation threshold is a classic Monte Carlo exercise: run this experiment
thousands of times on large grids and average the fraction. No exact formula is known for
site percolation on the square lattice. The model describes fluid in porous rock, coffee in
a filter, the spread of fires through forests and of epidemics through populations, and the
point at which a random network suddenly becomes connected. The virtual-element trick
carries over to any "does anything on this side connect to anything on that side?"
question, for example in the game of Hex.

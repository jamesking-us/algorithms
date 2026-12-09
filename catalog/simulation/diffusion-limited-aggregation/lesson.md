## The idea

Thomas Witten and Leonard Sander (1981) wanted a model for soot, mineral dendrites and
other clusters that grow by collecting particles drifting at random. Their rule is
simple:

1. Start with a **seed** (pink) fixed in place.
2. Release a **walker** (orange) at a random cell on the edge of the grid. At each step it
   moves to one of its four neighbouring cells, chosen at random.
3. When the walker is next to the cluster, it **sticks** (green) and becomes part of the
   cluster. The number in a green cell says in which order the particles arrived.
4. A walker that steps off the grid is lost; the next one is released.

The cluster is solid: a walker that would step into it stays where it is. The run stops
once a particle sticks on a cell where walkers start, because from then on new walkers
would stick at once.

**The first walkers, step by step** follows three walkers across an 11 × 11 grid. After
that, and in the other inputs, only where each walker sticks is shown. **Branches grow
from the seed until they reach the edge** releases 663 walkers on a 19 × 19 grid; most
wander off, and the 49 that stick form a few thin, crooked arms rather than a blob.

## Why it works

A walker coming in from outside meets the parts of the cluster that stick out first. The
tip of a branch is exposed on three sides, while the cell at the bottom of a fjord between
two branches can only be reached by a walk that slips past both of them, which is
unlikely. So tips grow, the faster-growing tips shield the cells behind them even more,
and small random bumps become branches: an instability. The branches split again for the
same reason, giving a fractal with no typical width. In the plane, a DLA cluster of
radius `R` holds about `R^1.71` particles: more than a line (`R¹`), far fewer than a
filled disc (`R²`).

Making particles less sticky lets walkers reach deeper before they stick. **Sticking one
time in five: a denser cluster** uses the same random numbers to start, but a walker next
to the cluster sticks only with probability 0.2 at each step. The cluster takes 66
particles instead of 49 before it reaches the edge, with fatter branches. **Growing up
from the bottom edge, like frost** starts from the whole bottom row and releases walkers
from the top: 48 particles stick, and the tallest of the competing spikes wins the race to
the top while the short ones are starved.

## Cost

A random walk needs about `d²` steps to get `d` cells away, so on an `L` by `L` grid each
walker takes on the order of `L²` steps before it sticks or leaves. Most walkers are lost
(here 5 to 14 walkers are released for every one that sticks), and the cluster fills a vanishing
fraction of the grid. The grid itself takes `O(L²)` space. Real implementations save most
of the time by releasing walkers on a circle just outside the cluster, letting them take
long jumps while they are far from it, and killing those that wander too far.

## Pitfalls

- **Releasing next to the cluster.** Once the cluster reaches the release cells, new
  walkers stick at once and the edge fills up with a fake straight line. Stop, or release
  further out.
- **Walking into the cluster.** With stickiness below 1, a walker that fails to stick may
  try to step onto the cluster. Let it stay put; otherwise it can stick inside the cluster
  or twice on the same cell.
- **Lattice effects.** On a square grid large clusters grow faster along the axes and look
  like a cross; off-lattice walkers avoid that.
- **Lost walkers count.** The number of walkers released, not the number stuck, is what
  the run costs.

## In practice

Diffusion-limited growth explains the shapes of electrodeposited metal, mineral
dendrites in rock, frost and some snowflake arms, viscous fingering when water is pushed
into oil, lightning-like Lichtenberg figures and bacterial colonies under nutrient
shortage. Artists and game developers use DLA to grow coral, lightning, cracks, river
networks and mountain ridges, and it is a standard first example of a fractal produced by
a simple local rule.

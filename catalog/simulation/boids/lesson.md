## The idea

A flock of birds has no leader and no plan, yet it turns as one. Craig Reynolds showed in
1986 that three rules, each using only the neighbours a bird can see, are enough to get
that behaviour. His simulated birds are called *boids*. Every boid, every frame:

1. **Separation**: steer away from neighbours that are too close.
2. **Alignment**: steer towards the average velocity of the neighbours.
3. **Cohesion**: steer towards the average position of the neighbours.

The three pulls are added to the boid's velocity, each scaled by its weight, and the boid
keeps flying at a fixed cruising speed in the resulting direction. The box wraps around: a
boid that leaves on one side comes back on the other, and boids near opposite edges can see
each other across it.

On screen, boid 0 is orange, the circle round it is how far it can see, and the boids it
can see right now are yellow. The chart plots the *order* of the flock: the length of the
sum of all the velocities divided by the sum of the speeds. It is 1 when every boid flies
the same way and near 0 when they fly every which way.

**All three rules: a flock forms** starts from random positions and directions, with order
0.19; after 20 frames the boids have joined up and the order is 0.94. **Cohesion only:
clumps** pulls boids together but nothing lines them up: they gather, overshoot and circle,
and the order never rises above 0.23. **Separation only: spread out, no flock** pushes
neighbours apart and leaves the order low. **A predator scatters the flock** adds a hunter
that flies straight across the box; boids within its reach steer straight away. The order
climbs to 0.67 as a flock forms, then falls to 0.12 as the predator breaks it up.

## Why it works

No boid knows the flock's direction. Alignment makes each boid a little more like its
neighbours every frame, and because neighbourhoods overlap, agreement spreads from boid to
boid across the whole group, much as heat evens out through a metal bar. Cohesion keeps
boids within sight of each other so that the spreading can continue; separation stops them
from collapsing onto a single point. Remove alignment and nothing propagates direction;
remove cohesion and groups drift apart and stop influencing each other.

Every boid decides from the flock *as it was* at the start of the frame. The new velocities
are all computed first and only then do the boids move, the same "read the old state,
write the new" discipline as in the Game of Life. Moving each boid as soon as it decides
would let the order of the loop change the result.

## Cost

Each boid looks at every other boid, so a frame costs `O(b²)` for `b` boids, and `O(b)`
memory. With thousands of boids, a uniform grid of cells as wide as the sight radius (or a
k-d tree) lets each boid examine only nearby boids, bringing a frame down to about `O(b)`
when the density is bounded.

## Pitfalls

- **Square roots that are not needed.** "Is this boid within sight?" compares squared
  distances; only turning a velocity into a direction of fixed speed needs a square root.
- **The wrap-around.** In a wrapped box the offset to a neighbour is the shorter way round.
  Computing `x[j] - x[i]` directly makes boids near opposite edges pull each other across
  the whole box.
- **Weights.** The behaviour depends heavily on the three weights and the two radii. Too
  much cohesion makes a tight ball, too much separation a lattice, too little alignment a
  swarm with no direction.
- **Reproducibility.** The positions are floating-point numbers, so every language must
  do the same operations in the same order to draw the same flock. The site's eight
  versions do, and use one random number generator.

## In practice

Boids, and descendants of them, animate the bats and penguins in films and the crowds in
games. The same idea of local rules producing global order is used to steer drone swarms,
to model fish schools and pedestrian crowds, and in physics in the Vicsek model, where
self-propelled particles with only an alignment rule switch from disorder to collective
motion when the noise drops below a critical level.

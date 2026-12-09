## The idea

To simulate `n` bodies under gravity, every step needs the force on every body. Summing
over all the others costs `n − 1` interactions per body, which is `n²` in all. That is too
slow for a galaxy, or even for a few thousand stars. Josh Barnes and Piet Hut (1986)
noticed that a distant group of bodies pulls almost exactly like one body of their total
mass, placed at their centre of mass. Their algorithm decides which groups count as
distant by using a quadtree (an octree in three dimensions):

1. **Build the tree.** Insert the bodies one by one. A square that would hold two bodies
   splits into four, until every leaf holds at most one. On the way down, every square
   adds the body's mass and its mass times its position, so each square knows its total
   mass and its centre of mass.
2. **Walk it for one body.** Start at the root. A square of side `s` whose centre of
   mass is at distance `d` from the body looks small when `s / d < θ`. In that case it
   pulls as a single body, and the walk does not go into it. Otherwise it is opened, and
   its four children are visited. A leaf always pulls directly.

The pull used here is gravity in two dimensions, `m · (dx, dy) / r²`. The test is written
as `s² < θ² · d²`, so the walk needs no square roots at all.

All four inputs compute the force on one target (orange) in the corner. Opened squares
turn yellow, and a square that pulls as a group turns green, with a diamond at its centre
of mass. Bodies that pull directly turn dark blue, and those inside a group sky blue. The
pink arrow is the exact force, drawn first. The vermilion arrow is the running total of
the approximation, which grows towards it with every interaction.

**θ = 0: every square is opened, and all 15 other bodies pull directly** shows the plain
sum: `s / d < 0` is never true, so the walk opens every square and ends with the exact
force. **θ = 0.5: the two far clusters pull as three groups of three** groups the
north-east cluster as two squares of side 16. Three of the four south-east bodies form a
third group, and the fourth, J, pulls directly. The result is 9 interactions instead of 15, and the force is within 0.1% of the exact one.
**θ = 1: bigger groups, 6 interactions, a slightly worse force** accepts squares of side
32. The whole north-east cluster is now one body, and the error grows to about 0.5%.
**41 bodies in three clusters: 12 interactions instead of 40** shows where the method
pays off. Eight groups and four nearby bodies give the force within 0.5%.

## Why it works

Seen from far away, a group of masses acts like one mass at its centre of mass, plus
corrections (the multipole expansion). The first correction, the dipole, is zero about
the centre of mass. The next one, the quadrupole, shrinks like `(s / d)²` relative to the
main term. The parameter θ caps `s / d`, and with it the relative error of each group's
pull. The errors of different groups also partly cancel, which is why the totals above
are much better than `θ²` suggests.

The quadtree makes the grouping automatic. Squares at every scale are ready, each with
its mass and centre of mass, and a nearby body is never lumped together with far-away
ones. Close to the target the walk opens small squares; far away it stops at big ones.
Since a square's distance grows as fast as its side when you look at bigger and bigger
squares, only a bounded number of squares are accepted at each level of the tree.

## Cost

Building the tree costs `O(n log n)` for bodies that are reasonably spread out, because
each insertion walks down one path. Updating the masses on the way adds nothing extra. A
walk with a fixed `θ > 0` accepts `O(1)` squares per level, so it costs `O(log n)`
interactions per body and `O(n log n)` for all of them. That is the change from `n²`
that made large simulations possible. With `θ = 0` the walk degenerates into the direct
sum, plus the cost of the tree. The tree has `O(n)` squares, except that two bodies very
close together need as many splits as it takes to separate them. Here the coordinates are
whole numbers in a square of side 64, so that is at most six splits.

## Pitfalls

- **The target's own square.** The centre of mass of a square that holds the target
  includes the target itself. Such a square must always be opened, or the body would
  partly pull on itself. With a large θ, a nearby big square can otherwise pass the
  test.
- **Coincident bodies.** Two bodies at the same position never separate, and the
  insertion splits forever. Real codes merge them or stop at a maximum depth.
- **Distance to the centre of mass, or to the square.** Measuring `d` to the centre of
  mass can wrongly accept a large square whose mass sits at the far side while the
  target is just outside it. Some codes measure to the nearest point of the square, or
  add the offset between the centre of mass and the square's centre to `s`.
- **Close encounters.** `1 / r` (or `1 / r²` in three dimensions) blows up when two
  bodies pass close together. Simulations add a softening length `ε` and use `r² + ε²`
  instead of `r²`.
- **θ trades speed for accuracy.** Values around 0.5 to 0.7 are typical. The error also
  depends on the arrangement of the bodies, so check it against a direct sum on a small
  case, as this topic does.

## In practice

Barnes-Hut trees are used in astrophysics (galaxy and cosmology codes such as GADGET use
tree methods, often combined with a particle mesh for the long-range forces) and in
molecular dynamics for long-range forces. They also appear in graph drawing: the
force-directed layouts of Gephi and d3-force use a Barnes-Hut quadtree for the repulsion
between nodes. In machine learning, Barnes-Hut t-SNE uses the same approximation to
embed hundreds of thousands of points. The fast multipole method of Greengard and
Rokhlin (1987) goes further. It groups targets as well as sources and keeps more terms
of the expansion, which gives `O(n)` time with a guaranteed error.

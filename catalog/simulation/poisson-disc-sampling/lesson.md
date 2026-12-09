## The idea

Scatter points uniformly at random and they clump: some land almost on top of each other,
and gaps open elsewhere. Many uses want points that look random but keep their distance:
trees in a forest, stipple dots in a drawing, sample positions in a renderer. A
*Poisson-disc* set is a set of random points no two of which are closer than a radius `r`,
packed so that no further point would fit.

Robert Bridson's algorithm (2007) grows such a set outwards from one random point. It keeps
an **active list** (yellow) of points that may still have room around them:

1. Pick an active point at random (orange). The two orange circles mark the ring between
   `r` and `2r` around it.
2. Throw up to `k` random candidates into that ring. A candidate closer than `r` to an
   existing point is rejected: it stays on the plane as a white dot, joined for one step by
   a blue line to the point it is too close to, and the rejected candidates disappear
   together at the end of the round. A candidate
   outside the plane is thrown away without being shown.
3. The first candidate with no point within `r` is kept and becomes active itself.
4. If all `k` candidates fail, the point is retired (green): the ring around it is full.

The run ends when the active list is empty. **Radius 2, eight tries per point** keeps 12
points in 23 rounds and rejects 68 candidates on the way. **Only two tries: points retire
too early, gaps remain** keeps 9: with two tries, a point with plenty of room left is
retired after two unlucky throws, and the last screen shows holes a disc would fit in.
**Radius 1.5: more points, a finer background grid** keeps 17.

## Why it works

No two kept points are closer than `r`, because every candidate is checked against every
point that could be within `r` of it before it is kept. The ring starts at `r`, so a
candidate never fails against the point it was thrown from, and ends at `2r`, so new points
land near the old ones and the set grows as a dense front rather than as scattered
islands. A point retires only after `k` failures, so with `k` around 30, as Bridson
suggests, the chance that real room is left near a retired point is tiny and the result is
close to maximal.

The check is fast because of the **background grid**, drawn beside the plane. Its cells
have side `r / √2`, so the diagonal of a cell is `r` and two points in one cell would be
closer than `r`: each cell holds at most one point, and shows its number (the numbers
skip, because rejected candidates are numbered too). A point within `r` of a candidate lies
at most two cells away from the candidate's cell, so the check looks at the 5 × 5 cells
around it, not at all the points. Distances are compared squared, so no square roots are
needed.

## Cost

Every round either keeps a point or retires one, and each point is kept once and retired
once, so there are at most `2n` rounds for `n` points, each with at most `k` candidates
checked against 25 cells: `O(n · k)` time. The background grid has one cell per `r² / 2`
of area, so the space is `O(n + area / r²)`; for a well-packed set the two terms are about
the same size. The naive alternative, *dart throwing* (try uniformly random points
anywhere and keep those far enough from all others), slows to a crawl as the plane fills,
because almost every dart lands where there is no room.

## Pitfalls

- **Too few tries.** Small `k` leaves gaps, as the second input shows. Bridson used
  `k = 30`; the inputs here use fewer to keep the run short.
- **Picking in order.** Taking the active points first in, first out, or always the newest,
  grows the set in visible rows or spirals. Pick at random.
- **The ring.** Candidates drawn uniformly by distance between `r` and `2r` crowd towards
  the inner circle; that is what this code and Bridson's paper do, and it is fine for the
  result, but it is not uniform over the area of the ring.
- **Edges.** Candidates outside the domain must be rejected, not clamped onto the border;
  clamping piles points up along the edges.
- **Cell size.** A cell side larger than `r / √2` can hold two points, and then one cell
  per entry is not enough.

## In practice

Poisson-disc sets give blue-noise sampling, prized in rendering because its errors look
like fine grain rather than structured aliasing. Games and procedural tools use it to place
trees, rocks and buildings that do not overlap; stippling and halftoning programs use it to
place dots; and it seeds Voronoi diagrams and meshes with well-shaped cells. Variants allow
a radius that changes across the plane, for denser points where detail is needed, and run
on surfaces and in three dimensions.

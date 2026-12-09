## The idea

A **self-organising map** (SOM, or Kohonen map) places a fixed arrangement of **units** in
the space of the data, so that units that are neighbours in the arrangement end up near
each other in the data too. Here the arrangement is the simplest one, a chain: unit 1 is
next to unit 2, unit 2 to unit 3, and so on. Each unit has a position on the plane.

Training presents one sample at a time, drawn at random from the data:

1. Find the **winner**, the unit closest to the sample (the best matching unit).
2. Move the winner part of the way towards the sample, by the current **rate**.
3. Move the winner's neighbours along the chain towards the sample too, by less the further
   along the chain they are: a unit d places away moves by rate · exp(−d² / 2σ²), where σ is
   the neighbourhood **width**. Units more than 2σ places away are left alone.

Both the rate and the width shrink in a straight line from their first value to their second
over the **steps** of training. Early on, a sample drags a large part of the chain with it
and the chain as a whole unfolds over the data; at the end each unit only fine-tunes its own
patch.

On screen the plane shows the samples as dots and the units as numbered diamonds joined by
the **chain** path. Each step draws a line from the sample to its winner, moves the winner
and its neighbours, and redraws the chain. The variable **neighbourhood** shows how many
places along the chain a move reaches; it changes whenever the shrinking width crosses a
whole number.

## Why it works

The neighbourhood is what makes the map ordered. When a sample pulls the winner, it also
pulls the winner's chain neighbours in the same direction, so units that are close on the
chain keep similar positions and end up winning nearby samples. As the width shrinks, the
units spread out to cover the data, but the order they took early on stays.

In **Points on a ring: the chain opens out around it** the ten units start in a small random
cluster in the middle and the 16 samples lie on a circle. In the first steps the
neighbourhood reaches 6 places, so the whole chain is dragged back and forth. The
neighbourhood shrinks to 5, 4, 3, 2 and finally 1 place by step 41 of 50. By the end the
chain runs round about three quarters of the ring, from unit 1 at (1.73, 6.21) over the top
to unit 10 at (4.70, 1.49), with no crossings. A chain has two ends, so it cannot close the
ring; the gap is where the ends meet.

**A square of points: the chain snakes through it** uses 25 samples on a 5 × 5 grid. A
one-dimensional chain cannot cover a two-dimensional square evenly, so it folds: it climbs
the left side, crosses the top and comes down the right, an upside-down U. With more units
and more steps it would fold more times, filling the square like a space-filling curve.

**Two clusters: a unit is left stranded in the gap** has eight units and two groups of five
samples. Units 1 to 4 settle on one cluster and 6 to 8 on the other, but unit 5 ends at
(4.42, 4.15), 1.71 away from the nearest sample. It is held there by its neighbours on both
sides: the chain must connect the clusters, and the unit in the middle wins no samples of
its own.

**No neighbourhood: units move alone and the chain tangles** uses a width of 0.3, so the
neighbourhood is 0: only the winner moves. This is plain online k-means. Four units that
happened to win early samples move out to the ring and keep winning; the other six never win
and stay in the starting cluster, 3.6 to 3.9 away from any sample. The units that did move
are in no particular order along the chain, which crosses itself twice.

## Cost

| Measure | Cost |
|---|---|
| Finding the winner | O(m · d) for m units in d dimensions |
| Moving the neighbourhood | O(m · d) at most |
| Training | O(T · m · d) for T samples presented |
| Memory | O(m · d) |

Distances are compared squared, so no square root is needed to find the winner.

## Pitfalls

- **Start wide, end narrow.** If the neighbourhood is small from the start, as in the last
  input, the order never forms; if it stays wide, the units cannot spread out to cover the
  data.
- **Dead units.** A unit that never wins only moves when a neighbour wins. With no
  neighbourhood such units stay where they started for ever.
- **Topology mismatch.** The shape of the map must suit the data: a chain folds inside a
  square and cannot close a ring. Two-dimensional grids of units are the common choice.
- **Units in empty space.** The map is continuous, so between two clusters some units are
  stretched into the gap and represent no data; a "U-matrix" of distances between
  neighbouring units is used to see such gaps.
- **Results depend on the seed.** The starting positions and the order of samples come from
  the seeded generator; another seed gives a different, often mirrored, map.

## In practice

Kohonen introduced the SOM in 1982, as a model of how maps form in the brain's cortex. It
has been used to visualise high-dimensional data on a 2-d grid of units (for example, maps
of documents, gene expression or customers), for colour quantisation, and as a fast
approximate solver for the travelling salesman problem: a ring of units pulled towards
cities settles into a short tour. Today t-SNE and UMAP are more common for visualisation,
but the SOM's idea of a neighbourhood that shrinks over training appears in many
competitive-learning and clustering methods.

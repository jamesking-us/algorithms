## The idea

A height map, a temperature field or a scan is often known only on a grid of sample
points. **Marching squares** (the 2D form of marching cubes, Lorensen and Cline, 1987)
draws the **contour line** where the field crosses a chosen level, one square cell at a
time, never looking at more than four samples at once.

The plane shows the samples as points labelled with their values, over a shading of the
field. A sample is inside if its value is at or above the level; inside points are green
("Inside (at or above the level)"). The algorithm visits the cells in reading order; the
current one is outlined in orange ("Cell being cased"). For each cell:

1. Turn its corners into a 4-bit **case number**: top left 8, top right 4, bottom right
   2, bottom left 1, each added if that corner is inside. The number goes into the
   "cases" grid beside the plane.
2. Look the case up in a table of 16 entries that says which edges of the cell the
   contour crosses and how to pair them up. Cases 0 and 15 (all outside, all inside)
   have no line.
3. On each crossed edge, place the crossing by **linear interpolation**: on an edge from
   value `a` to value `b`, at the fraction `t = (level − a)/(b − a)` of the way.
4. Draw each pair of crossings as a vermillion piece of the "Contour".

**One hill: a closed loop** contours a single hill at 4.5: twelve pieces join into one
loop round the top, and the interpolation makes it round rather than staircase-shaped.
**A low level: the contour runs off the edge** uses the same hill at 1.5: the level
cuts through the field near the border, so the contour is several open curves that end on
the edge of the grid, 20 pieces in all.

The other two inputs have two hills meeting diagonally in the middle, where one cell has
corners 8, 3, 8, 3: two inside corners facing each other across the cell (case 5 or 10).
The corners alone cannot say whether the hills are joined through the middle of that
cell or separated by a valley. The rule here takes the average of the four corners as the
value in the middle. In **Two hills at level 5.5: the saddle cell joins them** the
average, 5.5, is at the level, so the middle is inside: the cell is cut by two lines
that hug the outside corners, and one contour goes round both hills. In **The same hills
at level 6.5: the saddle cell parts them** the middle is outside: the lines cut off the
inside corners instead, and each hill gets its own loop.

## Why it works

Along an edge between an inside and an outside corner, a continuous field must cross
the level somewhere; between two corners on the same side it is assumed not to. So the
inside/outside pattern of a cell's corners fixes which edges have a crossing, and each
pattern has an even number of them: 0, 2 or 4. Pairing them so that the line separates
inside from outside corners gives the table. Neighbouring cells share edges, and both
compute the same crossing point from the same two values, so the pieces join into
continuous curves without any bookkeeping; a curve stops only at the border of the grid.

Linear interpolation assumes the field is a straight line along each edge, the simplest
guess that agrees with both samples, and puts the contour at the right place for any
field that is linear on the cell.

## Cost

Each cell needs four comparisons, one table lookup and at most four interpolations:
`O(1)`. A grid of `m × n` cells costs `O(m·n)`, however long the contour is, and each
cell is independent, so the work splits easily across threads or a GPU. Joining the
pieces into whole polylines (rather than drawing them one by one) needs a hash map from
edge to piece, still linear in total.

## Pitfalls

- **The ambiguous cases.** Cases 5 and 10 have two valid answers. Choosing one at random,
  or always the same one, can give holes and inconsistent topology; the middle value (or
  the asymptotic decider of Nielson and Hamann) chooses consistently.
- **At or above.** Samples exactly at the level must be treated the same way everywhere.
  Here "at" counts as inside; then a crossing can fall exactly on a corner, and the two
  cells sharing it must agree.
- **Division by zero.** Interpolation divides by `b − a`, never zero on a crossed edge,
  since one value is below the level and the other is not. Do not interpolate on edges
  the table did not choose.
- **Resolution.** Features smaller than a cell, like a thin ridge between samples, are
  missed entirely; sample more finely.

## In practice

Marching squares draws the contour lines of topographic maps and weather charts
(isobars, isotherms), outlines regions in medical and microscope images, and finds the
boundaries of metaballs and implicit shapes in games. Marching cubes, the same idea on a
3D grid with 256 cases, turns CT and MRI scans into surface meshes, and still underlies
most isosurface extraction.

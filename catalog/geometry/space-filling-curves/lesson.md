## The idea

A sorted index, such as a B-tree or a sorted file, can only order things along one line. To store
two-dimensional points in one so that a rectangle query reads few separate stretches, the cells of the
plane are numbered along a **space-filling curve**: a path that visits every cell of a 2^k by 2^k grid
once, and tends to keep cells that are near each other in the plane near each other along the path.
A point's position on the curve becomes its key.

The **Z-order** (Morton) curve numbers a cell by **interleaving the bits** of x and y: x's bits go to the
even positions and y's to the odd ones. Read two bits at a time from the top, each pair picks one of
four quadrants, then one of four sub-quadrants, and so on, always in the same order, which draws the
repeated "Z" on the left plane. The **Hilbert curve** uses the same quadrant choices but turns or
mirrors each quadrant so that the curve leaves one quadrant exactly where the next one begins. On the
right plane it never jumps: every step goes to a neighbouring cell.

The planes draw both curves four cells at a time. The diamond P is one cell, and the `encoding` table
shows how its key is built: one row per bit level, from the top, with x's and y's bits, the Z digit
(2 × y bit + x bit) and, after that level's rotation, the Hilbert bits and digit. Read top to bottom, the
digits in base 4 are the two keys.

Then a rectangle query is outlined on both planes. Its cells' keys are sorted and grouped into **ranges**
of consecutive keys, each drawn along the curve and listed in `Z ranges` and `Hilbert ranges`. Each range
is one contiguous read from an index sorted by key, so fewer ranges means fewer seeks.

The curves and the encodings are the real ones. The query is turned into ranges the simplest way, by
computing the key of every cell in the rectangle and sorting them; that is fine for a few dozen cells but
not for real data, where the decomposition recurses over quadrants instead (see Cost).

## Why it works

Both curves are built by the same recursion: a 2^k grid is four 2^(k−1) grids visited one after the
other. So every aligned square block of 2^j by 2^j cells is a single run of 4^j consecutive keys, on
either curve. A query rectangle can be cut into such blocks, and the number of ranges is at most the
number of blocks, merged where consecutive blocks happen to follow each other along the curve.

The two curves differ in how often consecutive blocks follow each other. Z-order always visits the four
quadrants in the same order (bottom-left, bottom-right, top-left, top-right), so going from the second
quadrant to the third it jumps right across the square: on the 8 by 8 grid, 31 of its 63 steps go to a
cell that does not touch the previous one. Hilbert's rotations remove every such jump, so a rectangle's
blocks are more often neighbours on the curve, and adjacent blocks more often merge into one range.

In **A rectangle across the middle: 6 ranges on Z, 3 on Hilbert** the query straddles the centre lines,
where Z-order's jumps are largest, and its 20 cells break into 6 Z ranges but only 3 Hilbert ranges. In
**A whole quadrant is one range on either curve** the query is an aligned 4 by 4 block, so it is one
range of 16 keys on both. In **One row of cells: Hilbert is no better here** a full row of 8 cells takes
4 ranges on both curves: a thin strip crosses many blocks, and Hilbert's turns do not help it. **A 4 by
4 grid, small enough to check by hand** repeats the first comparison where every key can be checked:
P = (2, 1) has Z index 6 and Hilbert index 13, and the query takes 6 ranges against 3.

The Hilbert digits come from the same bits as the Z digits: at each level the quadrant (rx, ry) gives
the digit (3 × rx) xor ry, and the remaining coordinates are then rotated or reflected into the
orientation of that quadrant before the next level is read.

## Cost

Computing a Z key is a bit interleave, O(k) for k bits per coordinate, or a few instructions with
lookup tables or the bit-deposit instructions of modern processors. A Hilbert key is also O(k) but with
a rotation at each level, a few times slower. Decoding is the same cost in reverse. Turning a query into
ranges by visiting every cell, as here, costs O(area × log area). Real systems recurse over quadrants
instead: a quadrant wholly inside the query is one range, one wholly outside is skipped, and only the
quadrants on the boundary are split further, which costs about the query's perimeter in cells at the
finest level used, and they usually stop early and accept a few extra cells in exchange for fewer
ranges.

## Pitfalls

- **Neither curve keeps every neighbour close.** Any curve through a grid must separate some
  neighbouring cells by a long way along the curve; Hilbert only makes this rarer. The one-row input
  shows a query where it gives no advantage at all.
- **Ranges are not the only cost.** Each range is a seek, but the cells read also count; a query
  planner trades the two, merging ranges separated by small gaps and filtering out the extra cells.
- **Orientation conventions.** Hilbert implementations differ in where the curve starts, which way the
  first quadrant turns, and whether x or y is the high bit. Keys from two implementations are not
  interchangeable unless they agree on all three.
- **Grid size.** Coordinates must be scaled to whole numbers of a fixed bit width first; points that
  share a cell share a key and are told apart only by a second sort key.

## In practice

Space-filling curves turn spatial data into keys that ordinary sorted storage can handle: Z-order
indexes in databases and key-value stores (sometimes with "Z-order clustering" of table files), geohash
strings (a Z-order encoding of latitude and longitude), the Hilbert-based cells of the S2 geometry
library, Hilbert-packed R-trees, and the layout of image tiles, textures and matrices in memory for
cache locality. For tree indexes that split space directly rather than ordering it along a curve, see
**Quadtree**, **k-d tree** and **R-tree**, and **B-tree** for the sorted index the keys are stored in.

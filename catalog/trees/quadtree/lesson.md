## The idea

A quadtree indexes points in the plane by cutting space into squares. It starts with one
square that covers everything. Each square holds at most `capacity` points. When a point
arrives at a square that is already full, the square splits into four equal quarters,
south-west, south-east, north-west and north-east, and hands its points down to them. A
square that has split holds no points itself: its four children cover it exactly, and they
can split again.

This version, where the squares are fixed by halving and the points sit in the leaves, is
called a point-region or bucket quadtree. The plane is all there is to see: every square is
drawn as an outline, and the squares are the tree. The root is the 64 by 64 square, a
split square's children are the four squares inside it, and the leaves are the squares
with nothing drawn inside them.

To insert a point, walk down from the root, at each split square choosing the quarter that
holds the point. The square reached turns orange. If it is full, the note says so, it
splits, and the walk goes on into the right quarter, which may itself be full. When the
point finds room it turns green. The variables show how many `squares` there are and the
`depth` of the deepest one.

A **range search** asks for every point inside a rectangle, drawn in pink. It starts at the
root. A square that overlaps the rectangle turns orange, and its points are tested: those
inside turn vermilion, the others blue. A square that does not overlap turns grey, and
neither it nor anything inside it is looked at: its points turn grey all at once.

## Why it works

Every point sits in exactly one leaf, the one whose square contains it, because the four
quarters of a square cover it without overlap. A point on a dividing line belongs to the
quarter to its east or north, so there is never a choice.

The search is correct because a square that misses the rectangle cannot hold a point inside
it: every point under a square lies within that square. So skipping it loses nothing. The
only points that are tested are those in leaves that overlap the rectangle.

## Cost

The depth depends on how close the points are, not on how many there are. Two points at
distance `d` in a square of side `s` can need about `log₂(s / d)` splits before they fall
into different quarters. Each split adds four squares, so the size is `O(n · depth)` in the
worst case, and an insertion costs `O(depth)`.

The two build inputs make the point:

- **Clustered points, one per square: deep subdivision** has 10 points, five of them in a
  small cluster between `(38, 40)` and `(46, 51)`. The squares around the cluster split
  four times in a row, down to squares of side 4, and the tree reaches depth 4 with 21
  squares.
- **Spread points, two per square** has 16 points scattered evenly, with room for two in
  each square. The same 21 squares are enough, at depth 2.

A range search visits the squares that overlap the rectangle and the children of those
squares, and tests only the points in overlapping leaves. **Range search: skip squares that
miss the rectangle** opens 11 of the 21 squares, skips the other 10, and tests 6 of the 14
points to find the 4 inside.

## Pitfalls

- **Duplicate points.** Two equal points can never be separated, so a square of capacity
  one that receives both splits for ever. Real code limits the depth, or lets leaves at the
  limit hold more points.
- **Clusters make the tree deep.** A handful of nearby points can create long chains of
  squares that hold almost nothing, as in the clustered input. Compressed quadtrees skip
  those chains.
- **Points on a boundary.** The rule for which quarter gets a point on a dividing line must
  match the overlap test of the search. Here squares are half-open, `x ≤ px < x + size`,
  and both use that.
- **A fixed outer square.** The root must contain every point that will ever be inserted.
  A point outside it needs the whole tree rebuilt around a larger square.

## In practice

Quadtrees, and octrees, their three-dimensional version, are used for collision detection
in games, for Barnes–Hut force calculation in n-body simulation, for tiles in web maps
(each zoom level halves the tile side), and for image compression. Spatial databases often
store points by their position along a Z-order curve, which is a quadtree flattened into a
sorted list. For points that need nearest-neighbour search more than updates, a k-d tree
adapts better to uneven data, because it splits at the median instead of the middle.

## The idea

To make an image narrower, the usual choices are to crop it, which cuts off whatever is at
the edge, or to squash it, which distorts everything. **Seam carving** removes the pixels
that matter least instead. It does this one **seam** at a time: a path of pixels from the top
row to the bottom, one per row, each in the same column as the one above or a column next to it.
Removing a seam takes one pixel out of every row, so the rows stay equally long, and the
pixels on either side close up.

What matters is measured by **energy**, how much the image changes across a pixel. Here that is
the difference between the pixel's left and right neighbours, plus the difference between the
ones above and below. Flat areas have low energy, edges and texture high. The best seam is the
one whose energies add up to least, and **dynamic programming** finds it:

cost[r][c] = energy[r][c] + the least of cost[r−1][c−1], cost[r−1][c] and cost[r−1][c+1].

The cheapest cell of the bottom row ends the best seam. Following the choices back up the rows
gives the whole seam.

The plane **picture** shows the image, with the seam drawn over it and the removed columns
shaded on the right. **energy** shows the energies, with hotter pixels brighter. The table
**cost** fills row by row, and the seam's cells are marked. After the last seam, the plane
**crop, columns, seams** shows three narrower pictures side by side. The first is cropped at
the right edge, the second has the cheapest whole columns dropped, and the third is carved.

## Why it works

Any seam that ends at (r, c) passes through one of the three pixels above it. The cheapest such
seam is the cheapest seam to that pixel above, plus the energy at (r, c). So once row r−1 holds
the cheapest cost to each of its pixels, row r follows from it. This is the same table as in
**minimum path sum**, with three moves instead of two. The idea is also the one behind
**edit distance**: the best path to a cell comes from the best paths to its neighbours.

One seam at a time is greedy. After a seam is removed, the energies near it change, so they are
recomputed before the next seam. Removing k seams at once, as k disjoint paths, could do
slightly better, but costs far more.

## Cost

One seam needs the energy of every pixel and one pass over the cost table, O(w·h) for an image
of width w and height h. Removing k seams costs O(k·w·h). Real implementations update only the
energies next to the removed seam, but the cost table must still be redone.

**Two objects on a plain ground: seams slip between them.** Two textured objects sit at opposite
corners, top left and bottom right, on a flat ground. A straight column cannot avoid both of
them, but a seam can. All three seams cost 0 and run through flat ground, bending around the
objects. Cropping three columns would lose energy 59, and dropping the three cheapest columns
would lose 46.

**Two towers on a plain sky: seams and columns agree, cropping cuts a tower.** Each tower is
straight, so the gap between them is a set of plain columns. The first two seams cost 4 each,
and the third must cross a tower's edge for 28. Dropping the cheapest columns loses the same
36. Cropping from the right cuts into a tower and loses 136.

**A plain object on a busy ground: the seams cut through the object.** Here the background is
textured and the object in the middle is flat. To an energy measure the object is the least
important part, so the seams go straight through it, and it shrinks while the noise around it
survives. They lose 58, against 80 for columns and 132 for cropping, yet the result is the
opposite of what a person wants.

## Pitfalls

- **Energy is not importance.** Faces, text and flat objects can have low energy. Real tools
  let the user paint regions to protect or to remove, or add a face detector's output to the
  energy.
- **Straight lines bend.** A seam that crosses a straight edge shifts the parts of the edge
  above and below it by one pixel. Many seams through the same edge make it visibly jagged.
- **Ties.** Here a tie in the row above goes to the pixel straight above, then to the left.
  Other choices give different seams of the same cost.
- **Edges of the image.** Edge pixels have only two pixels above them to choose from, and the
  energy at the border needs a rule for the missing neighbour.

## In practice

Content-aware resizing in photo editors is seam carving with a better energy, usually a gradient
magnitude over colour channels, with masks the user can paint. Adding seams instead of removing
them widens an image: duplicate the cheapest seams and blend them into their neighbours. Video
retargeting carves seams through time as well as space, using a graph cut instead of
dynamic programming, so that the seams do not flicker from frame to frame.

Stand-ins: the images are 10 by 7 grids of grey levels 1 to 9, and the energy is the simple
difference of neighbours described above.

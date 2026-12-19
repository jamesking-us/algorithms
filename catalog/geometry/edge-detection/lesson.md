## The idea

An **edge** is where an image changes brightness sharply, such as the outline of an object or
the border between two surfaces. Finding edges is the first step in many vision tasks, and the
**Canny** method does it in four stages:

1. **Blur** the image a little with the weights 1 2 1 / 2 4 2 / 1 2 1, divided by 16. A single
   noisy pixel then counts for less than a real change shared by its neighbours.
2. **Measure the gradient** with the **Sobel** filters, one for left-to-right change and one
   for top-to-bottom change. The gradient's strength is the length of that pair. It is large on
   both sides of an edge, so edges come out a few pixels thick.
3. **Thin** the edges with non-maximum suppression. A pixel survives only if its strength is at
   least that of both neighbours across the edge, along the gradient. Each edge is left one pixel
   wide.
4. **Hysteresis** uses two thresholds. A pixel above the high one is a **strong** edge, and
   one above the low one is **weak**. A weak pixel is kept only if a chain of weak pixels joins it
   to a strong one. Real edges are long and keep their faint parts. Isolated specks are dropped.

The **Hough transform** then finds straight lines among the edge pixels. Every line can be
written as x·cos θ + y·sin θ = ρ, where θ is the direction of the line's normal and ρ its
distance from the origin. Each edge pixel votes once for every angle θ, for the ρ of the line
through it at that angle. Pixels that lie on one line all vote for the same (θ, ρ), and its
count grows into a peak.

The plane **picture** shows each stage in turn: the image, the blurred image, the gradient
strength, and the thinned edges. Then the candidate pixels appear as dots. Strong ones are
marked as edges, and weak ones wait until a chain reaches them. Weak pixels left alone are
marked and removed. The plane **votes** is the Hough accumulator, with θ across and ρ up. It
fills one image row at a time, and the strongest peaks are marked with their vote counts. The
lines they stand for are drawn over the picture.

## Why it works

Sobel weighs the middle row (or column) twice as much as the two beside it, so it differentiates
in one direction and smooths a little in the other. Thinning keeps the ridge of the gradient,
the place where brightness changes fastest. Hysteresis follows the observation that a real
edge is a connected curve: its strong parts vouch for its weak parts, but noise does not come in
long chains.

In the Hough plane, the votes of one pixel trace a sine curve. All the pixels on a straight line
give curves that cross at one point, the line's (θ, ρ). Counting crossings finds lines even
when they have gaps or are cut by other shapes.

## Cost

Each filter visits every pixel once with a 3 by 3 window: O(w·h) for an image w wide and h
high. Hysteresis is a **breadth-first search** over 8 neighbours, also O(w·h), much like
**flood fill**. The Hough transform costs one vote per edge pixel per angle, O(e·a), and its
accumulator holds a·r cells for a angles and r distances.

**A bright square: four edges, four lines.** All 44 edge pixels are strong. The square is 14
pixels wide and 10 high. The Hough plane has two peaks at θ = 90°, for the top and bottom edges,
and two at θ = 0°, for the sides. The top edge gets all its 14 votes and the right side all its
10, but the bottom edge and the left side get only 10 and 6: their thinned pixels do not all lie
in one row or column.

**A square that fades into its background: hysteresis keeps the faint side.** The right side of
the square fades towards the background. 30 pixels are strong and 14 only weak, but every weak
one is joined to the strong outline, so all 44 are kept.

**A noisy square: weak specks with no strong neighbour are dropped.** Random noise of up to 2
grey levels is added. The low threshold of 5 lets 13 noisy specks through as weak, but none of
them touches a strong pixel, so hysteresis removes them all and the 44 outline pixels remain.

**A triangle: lines at 45, 90 and 135 degrees.** The two slanted sides vote along the
diagonals, so their peaks sit at θ = 45° and θ = 135°. The base gives the peak at 90°.

## Pitfalls

- **Thresholds.** Too high a low threshold breaks edges into pieces. Too low a high threshold
  lets noise in. They depend on the image's contrast and are often set from its gradient
  statistics.
- **Blur.** A wider blur removes more noise but rounds off corners and merges nearby edges.
  This page uses the smallest Gaussian there is.
- **Votes spread out.** A thinned edge can wander between two neighbouring rows or columns, so
  its votes split between two ρ values, as on two sides of **A bright square**. Peaks are found with a neighbourhood check so that one line is not reported twice.
- **Angle steps.** With only 12 angles, 15° apart, a line at 20° falls between two bins and
  gets a weaker peak. Finer angles cost more votes.
- **Borders.** The filters need neighbours, so the outermost pixels get no gradient here.

## In practice

Canny edges are a classic first stage for line, circle and shape detection, for document
scanners finding page borders, and for lane detection in driver assistance. The Hough transform
generalizes to circles (a three-number accumulator) and to any shape with a template, and
randomized and probabilistic versions vote with a sample of the pixels. Learned edge detectors
now often replace the hand-made filters, but the Sobel and Canny steps remain the usual
baseline. The same small-window sums appear in **convolution**, and **scanline polygon fill** draws
regions the other way round, from their outlines.

Stand-ins: the images are 24 by 16 grids of grey levels 0 to 9 drawn for this page. The noise is
drawn from the input's seed, and the Hough transform uses 12 angles.

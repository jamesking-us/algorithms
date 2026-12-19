## The idea

Fix one end of a rod and spin it steadily: its tip draws a circle. Fix a second, shorter rod to that
tip, spinning at its own speed, and a third to the second. The last tip, the pen, can draw
surprisingly intricate closed curves. These chains of circles on circles are **epicycles**, and the
discrete Fourier transform says exactly which chain draws a given outline.

Take the outline's n points in order (the closed path `outline` in the `drawing` plane) and read each as
a complex number z = x + iy. The transform turns them into n coefficients

    c_k = (1/n) * the sum over j of z_j * e^(-2 pi i k j / n).

Each coefficient is one rod. Its size |c_k| is the rod's length, the `radius` column of the
`circles` table. Its angle is the direction the rod starts in. And k is how many **turns** it makes
while the outline is traced once; the upper half of the k count as negative, turning clockwise.
Coefficient c_0 does not turn at all: it is the centre of the outline, where the chain is anchored.

The table lists the eight longest rods. The picture joins the chosen rods tip to tail, longest
first, as the **Chain of radii**, and steps time once round. The **Path of the pen** is what the last
tip draws. The `circles` variable says how many rods are in use (marked **Circle in use** in the
table), and the `error` chart plots the root-mean-square distance between the outline's points and
the pen at the matching moments.

## Why it works

The inverse transform is the statement that z_j is the sum of c_k * e^(2 pi i k j / n) over all k.
The term for k is a point going round a circle of radius |c_k|, k times per trip, and adding complex
numbers is joining arrows tip to tail. So the full chain passes through every point of the outline
at its own moment, exactly. Using fewer rods leaves out terms, and the squared error is the sum of
the squared lengths of the rods left out (Parseval's identity). Keeping the longest rods is
therefore the best choice for any given number.

- **square-few**: one circle draws a circle of radius 69; the error is 8.7. A second, turning three
  times the other way, pushes the sides flat and pulls the corners out: 3.8. With four the shape is
  a square with round corners: 1.7. Sharp corners are fine detail, and fine detail lives in the
  short, fast rods.
- **square-many**: six circles, then eight. The square's symmetry makes all but eight of its 32
  coefficients zero, so eight circles reproduce every point and the chart reaches 0.
- **star**: the two longest rods turn once forwards and four times backwards, and together draw a
  rounded pentagon. Twelve are needed before the points are sharp.
- **circle**: a circle that is not centred on the origin. c_0 moves the anchor to the circle's
  centre and one rod does the rest; every other radius is 0.
- **letter-overshoot**: the outline of a letter T, with long straight edges and eight corners. With
  five circles the pen swings 10.84 units beyond the outline's bounding box (the `furthest outside
  the outline's box` variable): a chain this short cannot turn a corner without swinging wide. With
  sixteen the excess is 1.00.

## Cost

The transform here is the direct sum, n terms for each of n coefficients: O(n²). Drawing one frame
with m circles is O(m). For the few dozen points on screen the direct sum is instant; for thousands
of points the same coefficients come from the
[fast Fourier transform](../fast-fourier-transform/) in O(n log n). Sorting the coefficients by
size is O(n log n).

## Pitfalls

- **The points must be evenly spaced in time**, not necessarily in distance. The pen passes point
  j at moment j/n; bunching the points along one edge makes the pen linger there.
- **Negative frequencies.** Index k above n/2 means n - k turns the other way. Treating it as k
  turns forwards gives a chain that agrees at the n sample moments and oscillates wildly in between.
- **Between the samples nothing is promised.** The full chain passes through the points; what it
  does between them depends on reading the frequencies as above.
- **Corners ring.** A truncated chain overshoots near sharp corners and wobbles along straight
  edges, as **letter-overshoot** shows. For an outline with an actual jump (an open path closed by
  force) the overshoot does not shrink as circles are added, only narrows: the Gibbs phenomenon.
- **Order by size, not by frequency**, if the aim is the best picture from few circles.

## In practice

Ptolemy's astronomy described planetary motion with a few epicycles, and the transform explains
why that could be made to fit: any periodic path is a sum of circles. Today the same decomposition
compresses shapes (Fourier descriptors keep a handful of coefficients per outline, which makes
them useful for comparing and recognising shapes), filters signals, and underlies audio and image
codecs, where small coefficients are dropped much as short rods are here.

The square root in the code is Newton's iteration written out by hand, so that the eight language
versions agree to the last digit; in your own code call the library's sqrt. Sines and cosines
come from this project's shared routines for the same reason. The mathematics is otherwise exactly
what is shown: the circles on screen are the coefficients, to scale.

## The idea

Real landscapes look alike at every scale: a mountain range has ridges, the ridges have
bumps, the bumps have pebbles. The **diamond-square algorithm** (Fournier, Fussell and
Carpenter, 1982, in its midpoint-displacement form; Miller, 1986) imitates that by
building a height map from coarse to fine. It works on a square grid of side `2^k + 1`,
here 9 or 17.

The "heights" table holds the grid, row 0 at the top; the "landscape" beside it shows the
heights known so far as a 3D relief, row 0 along the far edge. The four corners are set
from the input and marked green ("Corner"). Then, while the squares are bigger than one
cell, each pass halves them in two steps:

1. **Diamond step.** The middle of every square gets the average of the square's four
   corners plus a random offset. These cells turn yellow ("Set by a diamond step").
2. **Square step.** The middle of every edge of those squares gets the average of the
   points half a square away above, right, below and left of it (three of them on the
   border of the grid) plus a random offset. Those points form a diamond round it,
   hence the names.

Offsets are uniform between `−a` and `a`, where `a` ("offsets up to") starts at the
input's amplitude and is multiplied by the **roughness** after every pass. After each
pass the landscape is redrawn at the finer resolution.

**Roughness 0.6: hills and bumps** starts with an amplitude of 4 and passes with
offsets up to 4, 2.4 and 1.44: the middle lands at 2.2 and the heights end up between
−0.4 and 7.2, with clear bumps at the finest scale. **The same draws, roughness 0.3:
gentle hills** uses the same seed, so every random number is the same, but the offsets
shrink to 1.2 and 0.36: the first pass places the same big hill, and the later passes
add only small changes, a smooth landscape. **Corners at two heights: a rough slope**
starts with the far corners at 0 and the near ones at 8: the averages make a ramp, and
the offsets roughen it. **17 by 17: one more pass of detail** uses the seed of the
first input: its first three passes use the same random numbers, so its even rows and
columns are exactly the 9 by 9 landscape, and a fourth pass with offsets up to 0.864
fills in the points between.

## Why it works

Each pass adds detail at half the previous scale with offsets `roughness` times as large.
The result is statistically **self-similar**: zoom in on a quarter of the map and its
heights vary about `roughness` times as much as the whole map's, just as a quarter of a
real mountain range is a smaller range. A roughness of `2^(−H)` gives a surface like
fractional Brownian motion with Hurst exponent `H`: 0.5 is ordinary Brownian roughness,
values near 1 smooth hills, values near 0 a jagged surface.

Averaging before adding the offset makes every new point consistent with the points
around it, so the coarse shape chosen in the first passes survives: later passes can only
move a point by the sum of the remaining offsets, which shrinks geometrically.

## Cost

A grid of `n = (2^k + 1)²` points is filled in `k` passes, and every point is set once,
with one random number and an average of up to four neighbours: `O(n)` time and space.
That is as cheap as a height map can be, which is why the algorithm was popular for real
time terrain in early games and flight simulators.

## Pitfalls

- **Grid size.** It needs side `2^k + 1`; other sizes have to be cropped from a bigger
  grid.
- **Square-step order.** All diamond-step points of a pass must exist before the square
  step reads them, and the square step reads only points set in earlier steps.
- **Visible creases.** Points on the lines of the first, coarsest squares are set from
  fewer, farther neighbours, and the result shows straight ridges and valleys along those
  lines. Perlin and simplex noise do not have this artefact.
- **Border points.** An edge midpoint on the border has only three neighbours; dividing
  by 4 anyway pulls borders down. Wrapping round instead gives a map that tiles.

## In practice

Diamond-square and midpoint displacement made the fractal mountains of 1980s computer
graphics and still appear in quick terrain generators, plasma effects and procedural
textures. Larger engines usually prefer gradient noise (Perlin, simplex) summed over
octaves, which has no creases and can be evaluated anywhere without filling a grid, then
add erosion simulation for realism.

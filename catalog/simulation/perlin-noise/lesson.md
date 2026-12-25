## The idea

Ken Perlin worked on the film *Tron* (1982) and was bothered by how machine-like everything
looked. In 1983 he set out to make random-looking textures that did not look like television
static: smooth hills and valleys, with features of about one size. His answer was *gradient
noise*. Fix a lattice of points, one unit apart, and give each a random **gradient**: in one
dimension a slope, in two a direction. The noise is 0 at every lattice point and rises or
falls away from it as the gradient says. Between two lattice points the two predictions
disagree, and the noise blends them.

In one dimension, with gradients `g₀` and `g₁` at the ends of a cell and `u` the distance
from the left end (0 to 1):

- the left gradient predicts `left = g₀ · u` (a line through the left end with slope `g₀`);
- the right gradient predicts `right = g₁ · (u − 1)`;
- the noise is `left + fade(u) · (right − left)`, where `fade(u) = 6u⁵ − 15u⁴ + 10u³`.

On screen the short dark blue ticks are the gradients. For the cell being sampled, the yellow
line is the left gradient's prediction and the pink one the right's; the light blue curve
starts along the yellow line, ends along the pink one, and is 0 at both lattice points.

**One dimension: lines blended by the fade curve** samples eight cells, eight times each.
**The same gradients without the fade curve: kinks** blends with `u` itself: every cell
becomes a symmetric arch, and where two cells meet the curve turns sharply. **Three
octaves: finer and finer detail** adds noise at twice the frequency and half the amplitude,
twice; the chart shows each octave and the plane their sum, the shape of the first octave
roughened by the others. **Two dimensions: a table of samples and the field** gives each
of the 5 × 5 lattice points (the dots) a random unit vector (the strokes leaving them),
moves a probe over the centre of every quarter cell (0.25, 0.75, …) to fill the 8 × 8
table, and finally colours the whole plane with the noise field. The table is laid out like
the plane, with `y` growing upwards.

## Why it works

The fade curve is chosen for its ends: `fade(0) = 0`, `fade(1) = 1`, and its first and
second derivatives are 0 at both. So at the left end of a cell the noise is exactly the
left line, with the left line's slope, and at the right end exactly the right line. The
cell to the right starts with that same line, so neighbouring cells join with matching
value, slope and curvature. Blending with `u` itself (the second input) matches the values
but not the slopes, which is the kink. Perlin's first version used `3u² − 2u³`, which
matches slopes but not curvature; the quintic came in his 2002 "improved noise".

In two dimensions each corner of the cell predicts `gradient · (offset from the corner)`,
the four predictions are blended along `x` with `fade(u)` and then along `y` with
`fade(v)`. The noise has features about one lattice unit across because every gradient
influences only the cells around it. The same lattice point always gets the same gradient,
so the noise is a fixed function: ask for the same point twice and the answer is the same,
which is what lets a game generate terrain lazily as the player walks.

## Cost

A sample in `d` dimensions combines the `2ᵈ` corners of its cell: `O(2ᵈ)` time, two
corners here in one dimension and four in two. `k` octaves cost `k` samples. The lattice
needs one gradient per point; real implementations do not store it but compute it by
hashing the lattice coordinates into a fixed table of 256 random numbers. Simplex noise,
Perlin's 2001 successor, uses a triangular lattice with `d + 1` corners per cell instead of
`2ᵈ`, which matters in higher dimensions.

## Pitfalls

- **Linear blending.** Interpolating with `u` gives visible creases along the lattice
  lines. Use the fade curve.
- **Floor of negatives.** Truncating `-0.5` towards zero gives cell 0, not cell -1; use a
  proper floor (this code keeps coordinates non-negative).
- **The lattice shows.** Noise is 0 at every lattice point and gradient noise has a slight
  grid bias. Rotating or offsetting octaves hides it.
- **Range.** Perlin noise is not uniformly distributed and does not fill `[-1, 1]`: here the
  one-dimensional samples stay within about ±0.45. Scale it to the range you need.
- **Same seed, same world.** The gradients come from a seeded generator so that the noise
  can be reproduced; a different generator, or the same one called in another order, gives
  another world.

## In practice

Perlin noise won its inventor an Academy Award in 1997. It and its successors (simplex
noise, OpenSimplex) generate terrain in games such as *Minecraft*, clouds, fire, marble and
wood textures in renderers and shaders, and natural-looking motion in animation, where a
1-d noise drives the wobble of a hand-held camera. Fractal sums of octaves ("fractional
Brownian motion") are the standard way to give the result detail at every scale.

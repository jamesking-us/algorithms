## The idea

Steven Worley (1996) built a texture from distances. Scatter a few **feature points** at
random. At any point `p`, let `F1(p)` be the distance to the nearest feature point and
`F2(p)` the distance to the second nearest. Drawn as brightness, `F1` gives cells like
those under a microscope, stones in a wall, or scales; `F2 − F1` gives the network of
borders between them.

The plane shows the feature points, labelled `f0`, `f1` and so on. The algorithm then
samples the noise at the centre of every unit square, row by row from the top: the
diamond "sample" moves to the centre, a line joins it to the feature it measures from
(for `F2 − F1`, to both features), and the value goes into the "samples" table, whose row
and column labels are the sample's `y` and `x`. At the end the probe is removed and the
whole plane is coloured with the noise, sampled four times more finely.

**F1: distance to the nearest feature** uses seven features. The table holds small
numbers near each feature and larger ones far from all of them; on the plane each
feature sits at the low point of a cone, and the cones meet in creases. **F2 − F1: the
borders between cells** uses the same features. Now the value is 0 wherever two features
are equally near, so the creases become low lines, the borders of the cells, and the
cells' middles are high. **F1 in the Manhattan metric: diamond-cornered cells**
measures distance as `|dx| + |dy|`, as a taxi on a street grid would; the cones become
square pyramids turned 45 degrees, and the borders run horizontally, vertically or
diagonally. **Fourteen features, F2 − F1: a finer mesh** doubles the features, and the
cells get smaller.

## Why it works

Every point belongs to the cell of its nearest feature: these cells are the **Voronoi
diagram** of the features, and their borders are exactly the points with two nearest
features, where `F2 − F1 = 0`. Inside a cell, `F1` is the distance to the cell's own
feature, which grows smoothly from 0 at the feature, so every cell is a cone; where two
cones meet, `F1` has a ridge but no jump, which is why the texture is continuous.
Random feature points give irregular cells of similar size, the look of natural
cellular structures. Other combinations, such as `F2`, `F1 · F2` or `F3`, and other
distances give a whole family of textures from the same ingredients.

The Euclidean distance needs a square root; here it is computed as
`exp(½ · ln(dx² + dy²))` with the project's exact-everywhere `fmath`, so the noise is the
same to the last bit in every language. Comparing squared distances would find the same
nearest features without any root.

## Cost

Done directly, every sample compares all `f` features: `O(f)` per sample, and here
`O(f · s²)` for an `s × s` table. Worley's practical version places features with a
pseudo-random number per cell of a grid and only checks the 9 cells around the sample
(27 in 3D), which makes each sample `O(1)` and lets the noise be evaluated anywhere, at
any scale, without storing the features.

## Pitfalls

- **Edge effects.** Features are placed only inside the square, so samples near the edge
  are farther from any feature than samples in the middle. Tiling textures place the
  features in a wrapped space and measure distances round it.
- **Ties.** Two features at exactly the same distance must be ordered the same way
  every time (here the feature listed first wins), or `F1` and `F2` swap from one run to
  the next. The value of `F2 − F1` is 0 either way.
- **A single feature.** With one feature there is no `F2`; here `F2` is taken as `F1`.
- **Square roots in the inner loop.** Compare squared distances, and take the root of only
  the two winners.

## In practice

Worley noise is a standard procedural texture in renderers, shader libraries and
game engines: stone, cobbles, cracked earth, water caustics, skin, honeycombs and the
cells of biology. It is often combined with Perlin noise and layered over several
scales. The underlying Voronoi diagram is used far beyond textures, from nearest-post-office
maps and mobile-phone cell planning to crystal growth and the layout of cities in games.

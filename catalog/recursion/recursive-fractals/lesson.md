## The idea

A fractal of this kind is drawn by a rule that replaces each piece with smaller copies of a
pattern. Applying the rule again to every copy, down to a fixed depth, gives a shape that
looks the same at every scale. The recursion mirrors the rule exactly: a call at depth `d`
makes its copies by calling itself at depth `d − 1`, and a call at depth 0 draws.

- The **Koch curve** replaces a straight segment with four segments a third as long: straight
  on, turn 60° left, turn 120° right, turn 60° left. **Koch curve, depth 3** draws it as one
  line that grows by one segment each time a depth-0 call returns.
- The **Koch snowflake** is three Koch curves round a triangle. **Koch snowflake, depth 2**
  goes round clockwise so that every bump points outwards.
- The **Sierpinski triangle** replaces a triangle with the three half-size triangles in its
  corners and leaves the middle one empty. **Sierpinski triangle, depth 3** outlines the
  triangle being split, then draws the smallest triangles as they are reached.
- The **H-tree** draws an H and then a half-size H centred on each of its four tips. In
  **H-tree, depth 2** the inner Hs and the smallest ones are drawn in different colours.

The call stack on the left shows the depth of each call, and the counter shows how many of
the smallest pieces have been drawn.

## Why it works

The Koch call is handed a start point, a direction and a length, and returns its end point.
The four sub-calls chain: each starts where the last ended, with its direction turned by
±60°. Their turns add up to zero, so the end point of the whole is the same as for one
straight segment of the original length. That is why the curve joins up, and why the three
sides of the snowflake close into a loop.

The Sierpinski call computes the midpoints of the three sides; the three corner triangles
are each made of one original corner and two midpoints. The H-tree call needs only the
centre and the size of its H; the tips are its four corners.

Angles come from `cos` and `sin` of multiples of 60°. Every language computes them with the
same arithmetic here, so the eight implementations draw the same points exactly.

## Cost

Each level multiplies the number of pieces: depth `d` draws `4ᵈ` Koch segments, `3 · 4ᵈ` for
the snowflake, `3ᵈ` Sierpinski triangles and `(4ᵈ⁺¹ − 1)/3` Hs. **Koch curve, depth 3** has
64 segments from 85 calls, **Sierpinski triangle, depth 3** 27 triangles from 40 calls and
**H-tree, depth 2** 21 Hs. The work is proportional to what is drawn, and grows exponentially
with the depth, while the recursion is only `d + 1` calls deep.

The shapes themselves behave oddly in the limit. The Koch curve gets `4/3` times longer at
each level, so its length grows without bound while it stays inside a fixed box. The
Sierpinski triangle keeps `3/4` of its area at each level, so the area goes to 0. Their
fractal dimensions are `log 4 / log 3 ≈ 1.26` and `log 3 / log 2 ≈ 1.58`: more than a line,
less than a surface.

## Pitfalls

- **Turning the wrong way.** With the turns reversed, the Koch bumps point inwards; on the
  snowflake that gives an "anti-snowflake".
- **Accumulating rounding error.** Walking along the curve adds each segment's end to the
  last, so tiny errors build up. Computing each point from the start and the angle, or using
  exact turns, keeps the drawing from drifting.
- **Depth.** Each extra level multiplies the output by 3 or 4. Beyond depth 6 or 7 the
  pieces are smaller than a pixel on most screens, and the drawing only gets slower.
- **Drawing inner pieces twice.** In the Sierpinski triangle only the smallest triangles are
  drawn; drawing every level as well hides the empty middles.

## In practice

The H-tree is a real circuit layout: it is used to distribute a clock signal on a chip, since
every tip is the same wire length from the centre and the signal arrives everywhere at the
same time. Fractal recursion generates terrain, coastlines and plants in graphics, usually
with a random twist at each level, and L-systems describe such rules as string rewriting.
The same pattern of "split into smaller copies and recurse" is the shape of quadtrees and of
divide and conquer algorithms in general.

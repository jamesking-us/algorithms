## The idea

A 3D scene is drawn as a heap of flat triangles. Where two of them overlap on the screen,
only the nearer one should be visible. The painter's way, sorting the triangles from far to
near and drawing them in that order, breaks down when triangles pass through each other or
overlap in a cycle, and sorting costs time every frame.

The **z-buffer** needs no sorting. Besides the colour of every pixel, it keeps the pixel's
**depth**: how far away the surface drawn there is. Every pixel starts infinitely far, here
at depth 10, with no colour. To draw a triangle, find the pixels whose centres it covers.
For each of them, work out the triangle's depth at that pixel and compare it with the stored
one. If the triangle is nearer, it wins: both the depth and the colour of the pixel are
overwritten. If not, the pixel stays as it was, and this part of the triangle is hidden.

The plane called scene shows the triangles as seen from the front, each with its own colour and
a diamond with its name. The table **depth** is the z-buffer; **colour** shows which
triangle each pixel belongs to, in that triangle's colour. Each triangle's count of
`painted` and `hidden` pixels is shown when it is done.

## Why it works

After any number of triangles, each pixel holds the depth and colour of the nearest triangle
drawn so far that covers it. A new triangle either is nearer, and replaces it, or is not, and
leaves it. So after the last triangle, each pixel shows the nearest of all: the visible
surface. The order of drawing changes how many pixels are written, but not the final image.

Depth across a triangle varies linearly. A pixel centre inside the triangle splits it into
three small triangles, one opposite each corner, and their areas relative to the whole are
the **barycentric weights** of the centre. They add up to 1, and they give the depth by
blending the corners' depths. The same areas, as signed cross products, decide whether the
centre is inside the triangle at all: it is inside when all three are non-negative.

## Cost

Every covered pixel is tested once per triangle that covers it: the cost is the total area
of all triangles, plus a constant per triangle. It does not depend on the order or the number
of overlaps, and no sorting is needed. The price is memory: one depth per pixel, as much
again as the image.

**Drawn back to front: nothing is hidden** draws triangles from far (depth 8) to near
(depth 2). Each new one is nearer than everything under it, so every covered pixel is
painted, as a painter would: 29, 28 and 16 pixels, and no pixel hidden. **The middle triangle
comes last, and the near one hides it** draws the near triangle A first. The far triangle B,
drawn second, lies entirely behind it: all 12 of its pixels are hidden. The middle triangle
C, drawn last, is hidden in 2 pixels where it slips behind A, and painted in 15. **Two tilted
triangles pass through each other** has two triangles that each slope from near to far in
opposite directions. There is no right order to draw them in, yet the z-buffer gets it right
pixel by pixel: where B is nearer it paints over A, and where it is farther its 7 pixels are
hidden.

## Pitfalls

- **Depth precision.** Real z-buffers store depth in 24 or 32 bits, and with a perspective
  camera the precision is much finer near the viewer than far away. Two surfaces very close
  together far away then flicker between each other, called z-fighting.
- **Ties.** Two triangles at exactly the same depth at a pixel: here the first one stays,
  because the test is strictly nearer. Graphics APIs let the test be chosen.
- **Shared edges.** A pixel centre exactly on an edge shared by two triangles must be drawn
  by exactly one of them, or it is drawn twice or not at all. Real rasterizers use a
  tie-break rule for edges.
- **Perspective.** Depth is linear across a triangle on screen only after the perspective
  divide. Colours and textures must be interpolated in a perspective-correct way.
- **Transparency.** A z-buffer keeps one surface per pixel. Semi-transparent triangles need
  the surfaces behind them, so they are usually sorted and drawn after the opaque ones.

## In practice

Every graphics card implements the z-buffer in hardware, and every 3D game uses it. Modern
renderers often draw the scene's depth once first, with no colour, so that the expensive
lighting work runs only for the visible pixel of each position. Shadow maps are z-buffers
drawn from the light's point of view, and occlusion culling reads a coarse z-buffer to skip
objects that are certain to be hidden.

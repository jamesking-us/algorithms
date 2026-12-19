## The idea

Some displays and printers can only show black or white. A grey image must then be turned into
a pattern of black and white pixels that, seen from a distance, looks grey. This is
**dithering**, and this page compares three ways to do it.

1. **Threshold.** Each pixel becomes white if it is at least half grey, and black if not. Every
   shade between is lost, and smooth gradients turn into hard bands.
2. **Ordered dithering.** Each pixel is compared with its own threshold, taken from a 4 by 4
   **Bayer matrix** tiled over the image. The 16 thresholds are spread evenly between 0 and 1,
   in an order that scatters them. A grey of 44% beats about 44% of the thresholds, so it becomes
   a fixed pattern with about 44% white.
3. **Floyd-Steinberg error diffusion.** Go through the pixels in reading order. Round each one to
   black or white, and pass the **rounding error**, the grey it wanted minus what it got, on to
   the four neighbours not yet visited: 7/16 to the right, and 3/16, 5/16 and 1/16 to the three
   pixels below. What one pixel gets wrong, the next ones make up for.

The plane **pictures** shows four versions in a square: the grey original top left, threshold
top right, Bayer bottom left, and error diffusion bottom right, which fills in row by row. The
grid **buffer** is the working copy of the image for error diffusion. Watch the first two rows
pixel by pixel. Each pixel becomes 0 or 1, marked as white or black, and the error is added
to the numbers of its neighbours. The remaining rows are shown one at a time, when each is done.
The shares of white pixels are listed for each method, beside the average grey.

## Why it works

Error diffusion keeps a running account. The error of each pixel is split into shares that add
up to 16/16, so the total brightness is conserved: apart from what falls off the right and
bottom edges, the sum of the output equals the sum of the input. In any region, the share of
white pixels tracks the average grey. And since each pixel corrects for its neighbours'
errors, the result has no fixed pattern: the error moves on, like the carry in an addition.

Ordered dithering conserves brightness only on average, over each 4 by 4 tile. Its patterns
are fixed, so the result can be computed for each pixel independently, in any order.

## Cost

All three methods visit each pixel once: O(w·h) for an image w wide and h high. Threshold and
ordered dithering need no memory beyond the image and can run in parallel. Error diffusion must
go in order, since each pixel depends on those before it, and needs one extra row of errors.

**A grey ramp from black to white.** Threshold splits the ramp into a black half and a white half,
with a hard edge in the middle. Bayer and error diffusion both show the gradient, as patterns
that grow lighter from left to right, and both have 50% white, against an average grey of 49%.

**Flat grey at 44%: the threshold loses it all.** Every pixel is just below one half, so the
threshold turns the whole image black: 0% white. Bayer gives 45% in a regular cross-hatch, and
error diffusion 45% in an irregular scatter.

**A shaded ball on a wall.** The ball has a bright highlight and a dark shadow beneath it.
Threshold keeps only the highlight, 21% white against an average grey of 41%. Bayer gives 44%
and error diffusion 39%, both with the shading of the ball still visible.

## Pitfalls

- **Worms and stripes.** In flat areas, error diffusion in plain reading order can form regular
  diagonal lines. Going left to right and right to left on alternate rows, called serpentine
  order, breaks them up.
- **Grey levels near black or white.** A very light grey builds up error slowly, so white pixels
  appear late and in clumps at the start of the image.
- **The error must be computed exactly.** Rounding each share before adding it loses brightness.
  Here the shares are added as exact fractions of the error.
- **Colour.** For colour images each channel can be dithered separately, but the result looks
  better when the error is measured in a perceptual colour space against a fixed palette.
- **Gamma.** Grey levels in image files are usually not proportional to light. Dithering the
  stored values directly makes mid-greys come out too dark or too light.

## In practice

Error diffusion with these weights is used by printers, e-ink readers, newspaper halftones and
GIF palettes, and other weight sets (Jarvis, Stucki, Atkinson) spread the error further.
Ordered dithering is used where each pixel must be computed on its own, as in shaders and
graphics hardware, and its patterns compress well. Both are ways to choose which pixels to
light up, like the line drawers in **Bresenham's line** and **Xiaolin Wu's line**: Bresenham carries an
error term along the line in the same way, and Wu shades pixels instead of choosing them.

Stand-ins: the images are small grids of grey levels from 0 (black) to 9 (white).

## The idea

A **convolution** turns one grid of numbers into another by sliding a small grid of
weights, the **kernel**, across it. At each stop the kernel covers a patch of the image the
same size as itself, called the **window**. Every covered pixel is multiplied by the weight
lying over it, the products are added, and the sum becomes one cell of the output. With the
window's top left corner at row r and column c of the image,

output[i][j] = Σ kernel[u][v] · image[r + u][c + v], taken over every cell (u, v) of the kernel.

Two settings control the sliding. The **stride** is how many cells the window moves between
stops. The **padding** is a border of imaginary zeros around the image, which lets the
window hang over the edge. Output cell (i, j) belongs to the window whose corner is at
r = i · stride − padding and c = j · stride − padding. For an image H cells high and a kernel k cells high, the output
has (H + 2 · padding − k) / stride + 1 rows, rounded down, and likewise for columns.

On screen the image is on the left, the kernel in the middle and the output on the right.
The orange cells of the image are the window. For the first two windows every product is
shown: one cell of the image is read, then the kernel cell lying over it, and `sum` in
Variables grows by their product. The finished sum is written into the output. After that a
note says that the remaining windows work the same way, and only the window, its sum and
the output cell are shown for each.

## Why it works

The sum is a measure of how well the patch under the window matches the kernel: large and
positive where bright pixels sit under positive weights and dark ones under negative
weights, zero where the two have nothing to do with each other. A kernel is a small pattern
to look for, and the output is a map of where it was found. Because the same weights are
used at every stop, a feature gives the same response wherever it appears in the image, and
the whole operation has only k² numbers to choose, however large the image is.

- **A vertical edge detector on a jagged edge.** The kernel is +1 down its left column and
  −1 down its right, so the sum is the left side of the window minus the right. Over the
  flat bright area that is 0. Where the window straddles the step from 7 to 1 in all three
  of its rows it is 3 · (7 − 1) = 18. The edge is one cell further right in the middle rows,
  and the 12s and 6s on either side of the 18s are windows that catch the step in only two
  rows or one.
- **A box blur: each pixel is smeared over nine outputs.** All weights are 1, so each output
  is the plain sum of its window. The lone 9 in the image falls inside nine different
  windows and appears in nine output cells; where a window holds both the 9 and the 6, the
  output is 15. Dividing by 9 would make it an average.
- **Stride 2: half the stops, a smaller output.** The kernel subtracts the row below from
  the row above, which finds horizontal edges. Moving two cells at a time leaves 3 × 3 stops
  in a 7 × 7 image instead of 5 × 5: the same picture of the edge at a quarter of the work
  and half the resolution.
- **Padding 1: the output keeps the image's size.** The kernel is 4 at the centre and −1 on
  the four neighbours, so it is 0 wherever a pixel equals the average of its neighbours and
  responds to corners (10) and edges (5) of the bright square. With a border of zeros the
  window can be centred on every pixel, including the corners, and the output is 5 × 5 like
  the image. In the first window only four of the nine products involve a real pixel.

## Cost

| Measure | Cost |
|---|---|
| One output cell | k² multiplications and additions |
| Whole output | O(H · W · k² / stride²) |
| Memory | the output, about H · W / stride² cells |

H and W are the image's height and width and k the side of the kernel. A kernel that is the
product of a column and a row (the box blur is one) can be applied as two passes of k
operations each instead of one pass of k².

## Pitfalls

- **The output shrinks.** Without padding a 3 × 3 kernel takes one cell off every side: the
  6 × 6 images here give 4 × 4 outputs. Repeating this soon leaves nothing.
- **Padding invents edges.** In the padded input the outer ring of the output reads 2 and
  −4 although the image is flat there. The zeros outside are darker than the 1s inside, and
  the kernel reports the difference.
- **Pixels near the border count for less.** In the blur input the 6 sits one cell from the
  corner and lies inside only four windows, not nine.
- **Stride that does not fit.** If H + 2 · padding − k is not a multiple of the stride, the
  last rows or columns are never under the window.
- **The name.** Strictly, convolution flips the kernel top to bottom and left to right
  before sliding it, and what is shown here is **cross-correlation**. Neural network
  libraries call the unflipped version convolution. For a symmetric kernel the two are the
  same; for the edge detectors the sign of the answer changes.
- **The range of the result.** Sums can be negative or far larger than any pixel. Rescale or
  clamp them before treating the output as an image, and check that the number type is wide
  enough to hold them.

## In practice

Blurring, sharpening and edge detection in image editors are convolutions with fixed
kernels like the ones here. A **convolutional neural network** uses the same operation but
learns the weights: each layer applies many kernels to many channels at once, adds a bias,
and passes the result through a non-linear function, so that early layers come to detect
edges and later ones textures and parts of objects. Stride or pooling reduces the
resolution from layer to layer. Because the arithmetic is the same small sum repeated
millions of times, it runs well on graphics processors; libraries rearrange it into large
matrix multiplications or, for big kernels, compute it with a fast Fourier transform. The same sliding sum in one dimension filters audio and smooths time series.

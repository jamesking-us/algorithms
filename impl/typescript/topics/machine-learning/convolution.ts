// Convolution: slide a small grid of weights over an image and, at every stop, add up weight times pixel.
import type { GridSpec, TracedGrid, Tracer } from '#algoviz';

/** Whether the window whose top left corner is (top, left) covers cell (r, c). */
function covers(top: number, left: number, size: number, r: number, c: number): boolean {
  return top <= r && r < top + size && left <= c && c < left + size;
}

function onImage(image: TracedGrid, r: number, c: number): boolean {
  return r >= 0 && r < image.rows() && c >= 0 && c < image.cols();
}

/** Show where the window is now: clear the cells it has left and mark the cells it has reached. */
function moveWindow(image: TracedGrid, size: number, oldTop: number, oldLeft: number, top: number, left: number): void {
  for (let r = oldTop; r < oldTop + size; r++) {
    for (let c = oldLeft; c < oldLeft + size; c++) {
      if (onImage(image, r, c) && !covers(top, left, size, r, c)) {
        image.mark(r, c, 'idle');
      }
    }
  }
  for (let r = top; r < top + size; r++) {
    for (let c = left; c < left + size; c++) {
      if (onImage(image, r, c) && !covers(oldTop, oldLeft, size, r, c)) {
        image.mark(r, c, 'active');
      }
    }
  }
}

/** The sum of kernel weight times image value over the window at (top, left). Outside the image counts as zero. */
function weightedSum(image: TracedGrid, kernel: TracedGrid, t: Tracer, top: number, left: number): number {
  let total = 0;
  for (let u = 0; u < kernel.rows(); u++) {
    for (let v = 0; v < kernel.cols(); v++) {
      const r = top + u;
      const c = left + v;
      if (onImage(image, r, c)) {
        const pixel = image.get(r, c);
        const weight = kernel.get(u, v);
        total += pixel * weight;
        t.set('sum', total);
      }
    }
  }
  return total;
}

/**
 * Fill `output`: cell (i, j) is the weighted sum for the window `stride` times (i, j) cells from the corner.
 *
 * `padding` is how far the first window hangs over the top and left edges. The first `shown`
 * windows are recorded product by product; after that only each window's sum is.
 */
function convolve(image: TracedGrid, kernel: TracedGrid, output: TracedGrid, t: Tracer, stride: number, padding: number, shown: number): void {
  const size = kernel.rows();
  let oldTop = -padding - size; // before its first stop the window is off the image, above it
  let oldLeft = -padding;
  for (let i = 0; i < output.rows(); i++) {
    for (let j = 0; j < output.cols(); j++) {
      const top = i * stride - padding;
      const left = j * stride - padding;
      moveWindow(image, size, oldTop, oldLeft, top, left);
      oldTop = top;
      oldLeft = left;
      const window = i * output.cols() + j;
      if (window === shown) {
        t.note('The remaining windows work the same way: only their sums are shown');
      }
      if (window >= shown) {
        t.pause();
      }
      const total = weightedSum(image, kernel, t, top, left);
      if (window >= shown) {
        t.resume();
        t.set('sum', total);
      }
      output.set(i, j, total);
    }
  }
  moveWindow(image, size, oldTop, oldLeft, image.rows(), oldLeft);
}

interface Input {
  image: GridSpec;
  kernel: GridSpec;
  stride: number;
  padding: number;
  shown: number;
}

export function run(input: Input, t: Tracer): void {
  const image = t.grid('image', input.image);
  const kernel = t.grid('kernel', input.kernel);
  const stride = input.stride;
  const padding = input.padding;
  const rows = Math.floor((image.rows() + 2 * padding - kernel.rows()) / stride) + 1;
  const cols = Math.floor((image.cols() + 2 * padding - kernel.cols()) / stride) + 1;
  const rowLabels: string[] = [];
  for (let i = 0; i < rows; i++) {
    rowLabels.push(String(i));
  }
  const colLabels: string[] = [];
  for (let j = 0; j < cols; j++) {
    colLabels.push(String(j));
  }
  const output = t.table('output', rowLabels, colLabels);
  t.set('stride', stride);
  t.set('padding', padding);
  convolve(image, kernel, output, t, stride, padding, input.shown);
}

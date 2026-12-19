// Convolution: slide a small grid of weights over an image and, at every stop, add up weight times pixel.
#include "algoviz/topic.h"

// Whether the window whose top left corner is (top, left) covers cell (r, c).
static bool covers(int top, int left, int size, int r, int c) {
  return top <= r && r < top + size && left <= c && c < left + size;
}

static bool on_image(const AvGrid *image, int r, int c) {
  return 0 <= r && r < av_grid_rows(image) && 0 <= c && c < av_grid_cols(image);
}

// Show where the window is now: clear the cells it has left and mark the cells it has reached.
static void move_window(AvGrid *image, int size, int old_top, int old_left, int top, int left) {
  for (int r = old_top; r < old_top + size; r++) {
    for (int c = old_left; c < old_left + size; c++) {
      if (on_image(image, r, c) && !covers(top, left, size, r, c)) av_grid_mark(image, r, c, "idle");
    }
  }
  for (int r = top; r < top + size; r++) {
    for (int c = left; c < left + size; c++) {
      if (on_image(image, r, c) && !covers(old_top, old_left, size, r, c)) av_grid_mark(image, r, c, "active");
    }
  }
}

// The sum of kernel weight times image value over the window at (top, left). Outside the image counts as zero.
static int weighted_sum(AvGrid *image, AvGrid *kernel, AvTracer *t, int top, int left) {
  int total = 0;
  for (int u = 0; u < av_grid_rows(kernel); u++) {
    for (int v = 0; v < av_grid_cols(kernel); v++) {
      const int r = top + u;
      const int c = left + v;
      if (on_image(image, r, c)) {
        const int pixel = av_grid_get(image, r, c);
        const int weight = av_grid_get(kernel, u, v);
        total += pixel * weight;
        av_set(t, "sum", av_int(total));
      }
    }
  }
  return total;
}

// Fill `output`: cell (i, j) is the weighted sum for the window `stride` times (i, j) cells from the corner.
//
// `padding` is how far the first window hangs over the top and left edges. The first `shown`
// windows are recorded product by product; after that only each window's sum is.
static void convolve(AvGrid *image, AvGrid *kernel, AvGrid *output, AvTracer *t, int stride, int padding, int shown) {
  const int size = av_grid_rows(kernel);
  int old_top = -padding - size;  // before its first stop the window is off the image, above it
  int old_left = -padding;
  for (int i = 0; i < av_grid_rows(output); i++) {
    for (int j = 0; j < av_grid_cols(output); j++) {
      const int top = i * stride - padding;
      const int left = j * stride - padding;
      move_window(image, size, old_top, old_left, top, left);
      old_top = top;
      old_left = left;
      const int window = i * av_grid_cols(output) + j;
      if (window == shown) av_note(t, "The remaining windows work the same way: only their sums are shown");
      if (window >= shown) av_pause(t);
      const int total = weighted_sum(image, kernel, t, top, left);
      if (window >= shown) {
        av_resume(t);
        av_set(t, "sum", av_int(total));
      }
      av_grid_set(output, i, j, total);
    }
  }
  move_window(image, size, old_top, old_left, av_grid_rows(image), old_left);
}

static const char **numbers(int count) {
  const char **labels = AV_NEW(const char *, count);
  for (int k = 0; k < count; k++) labels[k] = av_format("%d", k);
  return labels;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGrid *image = av_grid(t, "image", av_get(input, "image"));
  AvGrid *kernel = av_grid(t, "kernel", av_get(input, "kernel"));
  const int stride = (int)av_get_int(input, "stride");
  const int padding = (int)av_get_int(input, "padding");
  const int rows = (av_grid_rows(image) + 2 * padding - av_grid_rows(kernel)) / stride + 1;
  const int cols = (av_grid_cols(image) + 2 * padding - av_grid_cols(kernel)) / stride + 1;
  AvGrid *output = av_table(t, "output", numbers(rows), rows, numbers(cols), cols);
  av_set(t, "stride", av_int(stride));
  av_set(t, "padding", av_int(padding));
  convolve(image, kernel, output, t, stride, padding, (int)av_get_int(input, "shown"));
}

ALGOVIZ_TOPIC("machine-learning/convolution", run);

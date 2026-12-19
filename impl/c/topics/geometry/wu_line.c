// Xiaolin Wu's line: an anti-aliased line that lights two pixels in every column, in proportion.
//
// Step one pixel at a time along the axis the line covers more of, as Bresenham does. In each
// column the true line passes between two pixels; light both, each with the share of the line
// that is nearer to it. The fractional part of the line's height decides the split.
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>

#include "algoviz/topic.h"

// Add `coverage` of ink to pixel (x, y). y grows upward, so row 0 is the top. Ink already there
// (from another line) is kept: the new ink covers the share of the pixel that is still blank, so a
// pixel never gets brighter than 1.
static void plot(AvGrid *wu, int x, int y, double coverage) {
  const int r = av_grid_rows(wu) - 1 - y;
  if (coverage <= 0.0 || r < 0 || r >= av_grid_rows(wu) || x < 0 || x >= av_grid_cols(wu)) return;
  const double old = av_grid_get_real(wu, r, x);
  const double brightness = old + coverage - old * coverage;
  av_grid_set_real(wu, r, x, brightness);
  av_grid_mark(wu, r, x, brightness >= 0.5 ? "done" : "visited");
}

static void swap_ints(int *a, int *b) {
  const int c = *a;
  *a = *b;
  *b = c;
}

// Draw the line from (x0, y0) to (x1, y1) into `wu`, and the one-pixel-per-column line into `jagged`.
static void wu_line(AvGrid *wu, AvGrid *jagged, AvTracer *t, int x0, int y0, int x1, int y1) {
  // Walk along the longer axis, left to right. A steep line is drawn with x and y swapped.
  const bool steep = abs(y1 - y0) > abs(x1 - x0);
  if (steep) {
    swap_ints(&x0, &y0);
    swap_ints(&x1, &y1);
  }
  if (x0 > x1) {
    swap_ints(&x0, &x1);
    swap_ints(&y0, &y1);
  }
  const int dx = x1 - x0;
  const int dy = y1 - y0;
  av_set(t, "gradient", av_real(dx != 0 ? (double)dy / dx : 0.0));

  for (int x = x0; x <= x1; x++) {
    // Where the true line crosses this column. The product is a whole number, so the end lands exactly.
    const double y = dx != 0 ? y0 + (double)(dy * (x - x0)) / dx : (double)y0;
    const int below = (int)floor(y);
    const double fraction = y - below;
    av_set(t, "y", av_real(y));
    // The pixel below gets the share the line is far from the one above, and vice versa.
    plot(wu, steep ? below : x, steep ? x : below, 1.0 - fraction);
    plot(wu, steep ? below + 1 : x, steep ? x : below + 1, fraction);
    // Bresenham lights only the nearer of the two pixels, at full brightness.
    const int nearest = fraction > 0.5 ? below + 1 : below;
    const int a = steep ? nearest : x;
    const int b = steep ? x : nearest;
    const int r = av_grid_rows(jagged) - 1 - b;
    av_grid_set(jagged, r, a, 1);
    av_grid_mark(jagged, r, a, "done");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Half covered or more");
  av_legend(t, "visited", "Less than half covered");
  const int width = (int)av_get_int(input, "width");
  const int height = (int)av_get_int(input, "height");
  const char **rows = AV_NEW(const char *, height + 1);
  for (int y = height - 1; y >= 0; y--) rows[height - 1 - y] = av_format("%d", y);
  const char **cols = AV_NEW(const char *, width + 1);
  for (int x = 0; x < width; x++) cols[x] = av_format("%d", x);
  AvGrid *wu = av_table(t, "anti-aliased", rows, height, cols, width);
  AvGrid *jagged = av_table(t, "one pixel per column", rows, height, cols, width);
  const AvJson *lines = av_get(input, "lines");
  for (int k = 0; k < av_len(lines); k++) {
    const AvJson *line = av_at(lines, k);
    const int x0 = (int)av_at_int(line, 0);
    const int y0 = (int)av_at_int(line, 1);
    const int x1 = (int)av_at_int(line, 2);
    const int y1 = (int)av_at_int(line, 3);
    av_notef(t, "Draw a line from (%d, %d) to (%d, %d)", x0, y0, x1, y1);
    wu_line(wu, jagged, t, x0, y0, x1, y1);
  }
}

ALGOVIZ_TOPIC("geometry/wu-line", run);

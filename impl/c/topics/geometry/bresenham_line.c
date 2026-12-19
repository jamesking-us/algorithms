// Bresenham's line: the pixels nearest a straight line, found with integer additions only.
//
// Step one pixel at a time along the axis the line covers more of. An integer error term tracks
// how far the true line has drifted from the pixel being drawn; once the drift passes half a
// pixel, take one step along the other axis too. Everything is doubled so the half is an integer.
#include <stdbool.h>
#include <stdlib.h>

#include "algoviz/topic.h"

// Which pixels are lit, as one flat array indexed y * width + x.
typedef struct {
  bool *at;
  int width;
} Lit;

typedef struct {
  int x;
  int y;
} Pixel;
typedef AV_VEC(Pixel) Pixels;

// Light pixel (x, y) and write the error term into it. y grows upward, so row 0 is the top.
static void light(AvGrid *pixels, Lit *lit, int x, int y, int error) {
  const int r = av_grid_rows(pixels) - 1 - y;
  av_grid_set(pixels, r, x, error);
  av_grid_mark(pixels, r, x, lit->at[y * lit->width + x] ? "path" : "done");
  lit->at[y * lit->width + x] = true;
}

// Light the pixels of the line from (x0, y0) to (x1, y1), in any of the eight octants. Returns them in order.
static Pixels bresenham(AvGrid *pixels, AvTracer *t, Lit *lit, int x0, int y0, int x1, int y1) {
  const int dx = abs(x1 - x0);
  const int dy = abs(y1 - y0);
  const int sx = x1 >= x0 ? 1 : -1;
  const int sy = y1 >= y0 ? 1 : -1;
  // The octant comes down to three choices: which axis is longer, and which way each one runs.
  const bool steep = dy > dx;
  const int major = steep ? dy : dx;
  const int minor = steep ? dx : dy;
  av_set(t, "major axis", av_str(steep ? "y" : "x"));
  av_set(t, "step", av_str(av_format("(%d, %d)", sx, sy)));
  int error = 2 * minor - major;  // twice the drift past the half-pixel mark, measured in units of 1 / major
  int x = x0;
  int y = y0;
  Pixels line = {0};
  for (int i = 0; i <= major; i++) {
    av_set(t, "error", av_int(error));
    light(pixels, lit, x, y, error);
    av_push(&line, (Pixel){x, y});
    if (error > 0) {  // the line has drifted more than half a pixel: step along the minor axis as well
      if (steep) {
        x += sx;
      } else {
        y += sy;
      }
      error -= 2 * major;
    }
    error += 2 * minor;
    if (steep) {
      y += sy;
    } else {
      x += sx;
    }
  }
  return line;
}

// Labels for the rows (y, top first) or columns (x) of the screen.
static const char **numbers(int count, bool descending) {
  const char **labels = AV_NEW(const char *, count + 1);
  for (int k = 0; k < count; k++) labels[k] = av_format("%d", descending ? count - 1 - k : k);
  return labels;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Lit");
  av_legend(t, "path", "Lit again");
  av_legend(t, "target", "End point");
  const int width = (int)av_get_int(input, "width");
  const int height = (int)av_get_int(input, "height");
  AvGrid *pixels = av_table(t, "pixels", numbers(height, true), height, numbers(width, false), width);
  Lit lit = {AV_NEW(bool, width * height + 1), width};
  const AvJson *lines = av_get(input, "lines");
  for (int k = 0; k < av_len(lines); k++) {
    const int *ends = av_as_ints(av_at(lines, k));
    av_notef(t, "Draw a line from (%d, %d) to (%d, %d)", ends[0], ends[1], ends[2], ends[3]);
    av_grid_mark(pixels, height - 1 - ends[3], ends[2], "target");
    bresenham(pixels, t, &lit, ends[0], ends[1], ends[2], ends[3]);
  }
}

ALGOVIZ_TOPIC("geometry/bresenham-line", run);

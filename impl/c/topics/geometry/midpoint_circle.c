// Midpoint circle: the pixels of a circle from one eighth of it, with integer arithmetic only.
//
// Start at the rightmost point and climb, one row per step, until the circle turns 45 degrees.
// In that eighth the circle moves left at most one column per row, so each step asks one
// question: is the point halfway between the two candidate columns inside the circle? An integer
// decision variable answers it, updated by additions alone. The circle's symmetry gives the other
// seven eighths for free.
#include "algoviz/topic.h"

typedef struct {
  int x;
  int y;
} Offset;
typedef AV_VEC(Offset) Offsets;

// Light pixel (x, y) if it is on the screen. y grows upward, so row 0 is the top.
static void light(AvGrid *pixels, int x, int y, const char *state) {
  if (x >= 0 && x < av_grid_cols(pixels) && y >= 0 && y < av_grid_rows(pixels)) {
    av_grid_mark(pixels, av_grid_rows(pixels) - 1 - y, x, state);
  }
}

// Light the circle of the given radius around (cx, cy). Returns the offsets computed in the first eighth.
static Offsets midpoint_circle(AvGrid *pixels, AvTracer *t, int cx, int cy, int radius) {
  int x = radius;
  int y = 0;
  // d = x(x - 1) + (y + 1)^2 - r^2, kept up to date by additions. It is negative exactly when the
  // point halfway between columns x - 1 and x, one row up, is inside the circle.
  int d = 1 - radius;
  Offsets eighth = {0};
  while (x >= y) {
    av_set(t, "d", av_int(d));
    // The seven mirror images: swap x and y, change their signs.
    const int mirrors[7][2] = {{y, x}, {-y, x}, {-x, y}, {-x, -y}, {-y, -x}, {y, -x}, {x, -y}};
    for (int k = 0; k < 7; k++) {
      light(pixels, cx + mirrors[k][0], cy + mirrors[k][1], "done");
    }
    // The pixel the arithmetic chose, last, so that its colour wins where mirror images coincide.
    if (cx + x >= 0 && cx + x < av_grid_cols(pixels) && cy + y >= 0 && cy + y < av_grid_rows(pixels)) {
      av_grid_set(pixels, av_grid_rows(pixels) - 1 - (cy + y), cx + x, d);
    }
    light(pixels, cx + x, cy + y, "path");
    av_push(&eighth, (Offset){x, y});
    y++;
    if (d < 0) {  // the midpoint is inside the circle: stay in this column
      d += 2 * y + 1;
    } else {  // the midpoint is outside: move one column in
      x--;
      d += 2 * (y - x) + 1;
    }
  }
  return eighth;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "path", "Computed");
  av_legend(t, "done", "Mirrored");
  const int size = (int)av_get_int(input, "size");
  const char **rows = AV_NEW(const char *, size + 1);
  const char **cols = AV_NEW(const char *, size + 1);
  for (int k = 0; k < size; k++) {
    rows[k] = av_format("%d", size - 1 - k);
    cols[k] = av_format("%d", k);
  }
  AvGrid *pixels = av_table(t, "pixels", rows, size, cols, size);
  const AvJson *circles = av_get(input, "circles");
  for (int k = 0; k < av_len(circles); k++) {
    const int *c = av_as_ints(av_at(circles, k));
    av_notef(t, "Draw a circle of radius %d around (%d, %d)", c[2], c[0], c[1]);
    midpoint_circle(pixels, t, c[0], c[1], c[2]);
  }
}

ALGOVIZ_TOPIC("geometry/midpoint-circle", run);

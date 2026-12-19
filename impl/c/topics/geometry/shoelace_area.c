// The shoelace formula: the signed area of a polygon from the cross products of its corners.
#include <stdint.h>
#include <stdlib.h>

#include "algoviz/topic.h"

// Point names: A, B, ..., Z, then A1, B1, ...
static const char *name(int i) {
  char letter = (char)('A' + i % 26);
  return i < 26 ? av_format("%c", letter) : av_format("%c%d", letter, i / 26);
}

// Return twice the signed area of the polygon with corners (xs[i], ys[i]), listed in order.
// Positive when the corners run counter-clockwise, negative when they run clockwise. Each edge
// adds x * next y - next x * y: twice the signed area of the triangle from the origin to that edge.
static int64_t shoelace(AvPlane *plane, AvTracer *t, AvGrid *table, const int *xs, const int *ys, int n) {
  int64_t total = 0;
  for (int i = 0; i < n; i++) {
    const int j = (i + 1) % n;
    av_plane_pair(plane, i, j);
    const int down = xs[i] * ys[j];  // one lace of the shoe: x times the next y
    const int up = xs[j] * ys[i];    // the other lace: the next x times y
    const int term = down - up;
    total += term;
    // The triangle from the origin to this edge counts with a plus when the edge goes
    // counter-clockwise around the origin, and with a minus when it goes clockwise.
    const double triangle[] = {0, 0, xs[i], ys[i], xs[j], ys[j]};
    av_plane_path(plane, "triangle", triangle, 3, true, term >= 0 ? "done" : "rejected");
    av_grid_set(table, i, 2, down);
    av_grid_set(table, i, 3, up);
    av_grid_set(table, i, 4, term);
    av_grid_set(table, i, 5, (int)total);
    av_set(t, "twice the area", av_int(total));
  }
  av_plane_path(plane, "triangle", NULL, 0, false, NULL);
  return total;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Adds area");
  av_legend(t, "rejected", "Takes area away");
  AvPlane *plane = av_plane(t, "plane", av_get(input, "plane"));
  const AvJson *polygon = av_get(input, "polygon");
  const int n = av_len(polygon);
  int *xs = AV_NEW(int, n + 1);
  int *ys = AV_NEW(int, n + 1);
  for (int i = 0; i < n; i++) {
    xs[i] = (int)av_at_int(av_at(polygon, i), 0);
    ys[i] = (int)av_at_int(av_at(polygon, i), 1);
  }
  const char **names = AV_NEW(const char *, n + 1);
  for (int i = 0; i < n; i++) names[i] = name(i);
  for (int i = 0; i < n; i++) av_plane_add_labelled(plane, xs[i], ys[i], names[i], "dot");
  av_plane_add_labelled(plane, 0, 0, "O", "diamond");
  double *outline = AV_NEW(double, 2 * n + 1);
  for (int i = 0; i < n; i++) {
    outline[2 * i] = xs[i];
    outline[2 * i + 1] = ys[i];
  }
  av_plane_path(plane, "polygon", outline, n, true, NULL);
  AvGrid *table = av_table(t, "terms", names, n, ((const char *[]){"x", "y", "x × next y", "next x × y", "term", "sum"}),
                           6);
  for (int i = 0; i < n; i++) {
    av_grid_set(table, i, 0, xs[i]);
    av_grid_set(table, i, 1, ys[i]);
  }
  const int64_t total = shoelace(plane, t, table, xs, ys, n);
  // Half the sum is the area, and its sign says which way round the corners go.
  av_set(t, "area", av_real((double)llabs(total) / 2));
  av_set(t, "orientation", av_str(total > 0 ? "counter-clockwise" : total < 0 ? "clockwise" : "none: no area"));
}

ALGOVIZ_TOPIC("geometry/shoelace-area", run);

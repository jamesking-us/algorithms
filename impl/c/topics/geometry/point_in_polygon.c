// Point in polygon by ray casting: shoot a ray to the right and count the edges it crosses.
#include <stdbool.h>

#include "algoviz/topic.h"

// Point names: A, B, ..., Z, then A1, B1, ...
static const char *name(int i) {
  char letter = (char)('A' + i % 26);
  return i < 26 ? av_format("%c", letter) : av_format("%c%d", letter, i / 26);
}

// Is the point inside the polygon? `polygon` lists the n corners in order as x0, y0, x1, y1, ...; the last
// joins the first. A point exactly on the boundary may be reported either way.
static bool inside(AvPlane *plane, AvTracer *t, const double *polygon, int n, int point) {
  const double x = av_plane_x(plane, point);
  const double y = av_plane_y(plane, point);
  av_plane_path(plane, "ray", ((double[]){x, y, av_plane_x_max(plane), y}), 2, false, "active");
  int crossings = 0;
  AvInts marks = {0};
  av_set(t, "crossings", av_int(crossings));
  for (int i = 0; i < n; i++) {
    const double ax = polygon[2 * i];
    const double ay = polygon[2 * i + 1];
    const double bx = polygon[2 * ((i + 1) % n)];
    const double by = polygon[2 * ((i + 1) % n) + 1];
    av_plane_path(plane, "edge", ((double[]){ax, ay, bx, by}), 2, false, "frontier");
    // The half-open rule: an end exactly level with the point counts as below it. An edge then
    // meets the ray's line only if exactly one of its ends is above, and a level edge never does.
    if ((ay > y) != (by > y)) {
      // Where the edge is level with the point. It is a crossing if that is to the right.
      const double level_x = ax + (y - ay) * (bx - ax) / (by - ay);
      if (level_x > x) {
        crossings++;
        const int mark = av_plane_add_labelled(plane, level_x, y, NULL, "diamond");
        av_push(&marks, mark);
        av_set(t, "crossings", av_int(crossings));
      }
    }
  }
  // Each crossing passes from inside to outside or back, and far to the right is outside.
  const bool odd = crossings % 2 == 1;
  av_plane_mark(plane, point, odd ? "done" : "rejected");
  if (marks.len > 0) av_plane_remove_all(plane, marks.items, marks.len);
  return odd;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "plane", av_get(input, "plane"));
  const AvJson *corners = av_get(input, "polygon");
  const int n = av_len(corners);
  double *polygon = AV_NEW(double, 2 * n);
  for (int i = 0; i < n; i++) {
    polygon[2 * i] = av_at_real(av_at(corners, i), 0);
    polygon[2 * i + 1] = av_at_real(av_at(corners, i), 1);
  }
  av_plane_path(plane, "polygon", polygon, n, true, NULL);
  int count = 0;
  const AvJson *queries = av_get(input, "queries");
  for (int k = 0; k < av_len(queries); k++) {
    const AvJson *query = av_at(queries, k);
    const int point = av_plane_add_labelled(plane, av_at_real(query, 0), av_at_real(query, 1), name(count), "dot");
    inside(plane, t, polygon, n, point);
    count++;
  }
  av_plane_path(plane, "edge", NULL, 0, false, NULL);
  av_plane_path(plane, "ray", NULL, 0, false, NULL);
}

ALGOVIZ_TOPIC("geometry/point-in-polygon", run);

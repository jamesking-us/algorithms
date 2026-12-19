// De Casteljau's algorithm: a point of a Bezier curve by repeated linear interpolation.
//
// For a parameter t between 0 and 1, replace each pair of neighbouring control points by the
// point a fraction t of the way from the first to the second. That leaves one point fewer. Do it
// again with the new points, and again, until one point is left: it is the curve's point at t.
#include <string.h>

#include "algoviz/topic.h"

// The colour of each level of the construction.
static const char *const LEVELS[5] = {"frontier", "active", "pivot", "visited", "target"};
// The name of each level's points: Q0, Q1, ... then R0, R1, ...; the last point is B.
static const char LETTERS[] = "QRSTUVWXYZ";

// The number a fraction t of the way from a to b.
static double lerp(double a, double b, double t) { return (1 - t) * a + t * b; }

// The curve's point at t, drawing the construction: each level of interpolated points and the lines through them.
static void de_casteljau(AvPlane *plane, double t_value, const AvInts *control, double point_xy[2]) {
  AvInts level = av_ints_copy(control);
  AvInts made = {0};
  int depth = 0;
  while (level.len > 1) {
    depth++;
    AvInts below = {0};
    for (int i = 0; i + 1 < level.len; i++) {
      av_plane_pair(plane, level.items[i], level.items[i + 1]);
      const double x = lerp(av_plane_x(plane, level.items[i]), av_plane_x(plane, level.items[i + 1]), t_value);
      const double y = lerp(av_plane_y(plane, level.items[i]), av_plane_y(plane, level.items[i + 1]), t_value);
      int added;
      if (level.len == 2) {
        added = av_plane_add_labelled(plane, x, y, "B", "diamond");
      } else {
        const char letter = LETTERS[(size_t)(depth - 1) % strlen(LETTERS)];
        added = av_plane_add_labelled(plane, x, y, av_format("%c%d", letter, i), "dot");
      }
      av_push(&below, added);
    }
    for (int k = 0; k < below.len; k++) av_push(&made, below.items[k]);
    if (below.len > 1) {
      const char *state = LEVELS[(depth - 1) % 5];
      av_plane_mark_all(plane, below.items, below.len, state);
      double *line = AV_NEW(double, 2 * below.len);
      for (int k = 0; k < below.len; k++) {
        line[2 * k] = av_plane_x(plane, below.items[k]);
        line[2 * k + 1] = av_plane_y(plane, below.items[k]);
      }
      av_plane_path(plane, av_format("level %d", depth), line, below.len, false, state);
    }
    level = below;
  }
  const int point = level.items[0];
  av_plane_mark(plane, point, "path");
  const double x = av_plane_x(plane, point);
  const double y = av_plane_y(plane, point);
  // Clear the construction away before the next t.
  av_plane_remove_all(plane, made.items, made.len);
  for (int d = 1; d < depth; d++) {
    av_plane_path(plane, av_format("level %d", d), NULL, 0, false, NULL);
  }
  point_xy[0] = x;
  point_xy[1] = y;
}

// The curve at t = 0, 1/steps, 2/steps, ..., 1, as x0, y0, x1, y1, ...
static AvReals trace_curve(AvPlane *plane, AvTracer *t, const AvInts *control, int steps) {
  AvReals curve = {0};
  for (int k = 0; k <= steps; k++) {
    const double t_value = (double)k / steps;
    av_set(t, "t", av_real(t_value));
    double xy[2];
    de_casteljau(plane, t_value, control, xy);
    av_push(&curve, xy[0]);
    av_push(&curve, xy[1]);
    if (k == 0) {
      av_plane_path(plane, "curve", curve.items, curve.len / 2, false, "done");
    } else {
      av_plane_extend(plane, "curve", xy[0], xy[1]);
    }
  }
  return curve;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "tree", "Control polygon");
  av_legend(t, "frontier", "Level 1");
  av_legend(t, "active", "Level 2");
  av_legend(t, "pivot", "Level 3");
  av_legend(t, "visited", "Level 4");
  av_legend(t, "path", "Point on the curve");
  av_legend(t, "done", "Curve");
  AvPlane *plane = av_plane(t, "plane", av_get(input, "plane"));
  AvInts control = {0};
  AvReals polygon = {0};
  const AvJson *points = av_get(input, "points");
  for (int k = 0; k < av_len(points); k++) {
    const AvJson *point = av_at(points, k);
    const char *label = av_format("P%d", control.len);
    const int added = av_plane_add_labelled(plane, av_at_real(point, 0), av_at_real(point, 1), label, "dot");
    av_push(&control, added);
    av_push(&polygon, av_plane_x(plane, added));
    av_push(&polygon, av_plane_y(plane, added));
  }
  av_plane_path(plane, "control polygon", polygon.items, polygon.len / 2, false, "tree");
  trace_curve(plane, t, &control, (int)av_get_int(input, "steps"));
}

ALGOVIZ_TOPIC("geometry/de-casteljau", run);

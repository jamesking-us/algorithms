// Graham scan: the convex hull of a set of points, by sorting them around a pivot and scanning.
#include <stdbool.h>

#include "algoviz/topic.h"

// Point names: A, B, ..., Z, then A1, B1, ...
static const char *name(int i) {
  char letter = (char)('A' + i % 26);
  return i < 26 ? av_format("%c", letter) : av_format("%c%d", letter, i / 26);
}

// Twice the signed area of the triangle o, a, b. Positive when the walk o -> a -> b turns left
// (counter-clockwise), negative when it turns right, zero when the three points lie on one line.
static double cross(const AvPlane *plane, int o, int a, int b) {
  const double ax = av_plane_x(plane, a) - av_plane_x(plane, o);
  const double ay = av_plane_y(plane, a) - av_plane_y(plane, o);
  const double bx = av_plane_x(plane, b) - av_plane_x(plane, o);
  const double by = av_plane_y(plane, b) - av_plane_y(plane, o);
  return ax * by - ay * bx;
}

// The lowest point, and the leftmost of those if several are equally low. It is always a corner.
static int lowest(const AvPlane *plane, const AvInts *points) {
  int best = points->items[0];
  for (int k = 0; k < points->len; k++) {
    const int p = points->items[k];
    if (av_plane_y(plane, p) < av_plane_y(plane, best) ||
        (av_plane_y(plane, p) == av_plane_y(plane, best) && av_plane_x(plane, p) < av_plane_x(plane, best))) {
      best = p;
    }
  }
  return best;
}

// A point as the pivot sees it: how far across and up it is from the pivot.
typedef struct {
  double dx;
  double dy;
  int p;
} Seen;

// Order two points by the direction in which the pivot sees them, counter-clockwise: negative when
// a comes first. No angle is computed: a comes first exactly when pivot -> a -> b turns left.
static int by_angle(const void *first, const void *second) {
  const Seen *a = first;
  const Seen *b = second;
  const double turn = a->dx * b->dy - a->dy * b->dx;
  if (turn != 0) return turn > 0 ? -1 : 1;
  // The same direction: the nearer one first, so that the scan meets the farther one later.
  const double near = a->dx * a->dx + a->dy * a->dy;
  const double far = b->dx * b->dx + b->dy * b->dy;
  if (near != far) return near < far ? -1 : 1;
  return a->p - b->p;
}

// The turn test: does the walk a -> b -> c turn left at b?
static bool turns_left(AvPlane *plane, AvTracer *t, int a, int b, int c) {
  av_plane_pair(plane, b, c);
  const double turn = cross(plane, a, b, c);
  av_set(t, "turn", av_str(turn > 0 ? "left" : turn < 0 ? "right" : "straight"));
  return turn > 0;
}

// Where the points are, for drawing a line through them: x0, y0, x1, y1, ...
static double *corners(const AvPlane *plane, const AvInts *points) {
  double *positions = AV_NEW(double, 2 * points->len + 1);
  for (int k = 0; k < points->len; k++) {
    positions[2 * k] = av_plane_x(plane, points->items[k]);
    positions[2 * k + 1] = av_plane_y(plane, points->items[k]);
  }
  return positions;
}

// Return the corners of the convex hull, counter-clockwise from the lowest point.
static AvInts graham_scan(AvPlane *plane, AvTracer *t, const AvInts *points) {
  const int pivot = lowest(plane, points);
  av_plane_mark(plane, pivot, "pivot");
  Seen *others = AV_NEW(Seen, points->len);
  int count = 0;
  for (int k = 0; k < points->len; k++) {
    const int p = points->items[k];
    if (p != pivot) {
      others[count++] = (Seen){av_plane_x(plane, p) - av_plane_x(plane, pivot),
                               av_plane_y(plane, p) - av_plane_y(plane, pivot), p};
    }
  }
  av_sort(others, count, sizeof others[0], by_angle);
  AvInts order = {0};
  av_push(&order, pivot);
  for (int k = 0; k < count; k++) av_push(&order, others[k].p);
  av_plane_path(plane, "sorted order", corners(plane, &order), order.len, true, NULL);

  AvInts hull = {0};  // a stack: the last element is the top
  av_push(&hull, pivot);
  av_plane_path(plane, "hull", corners(plane, &hull), hull.len, false, "active");
  for (int k = 1; k < order.len; k++) {
    const int p = order.items[k];
    // While the walk does not turn left at the top of the stack, the top is not a corner: pop it.
    while (hull.len >= 2 && !turns_left(plane, t, hull.items[hull.len - 2], av_last(&hull), p)) {
      av_plane_mark(plane, av_last(&hull), "rejected");
      hull.len--;
      av_plane_path(plane, "hull", corners(plane, &hull), hull.len, false, "active");
    }
    av_push(&hull, p);
    av_plane_extend(plane, "hull", av_plane_x(plane, p), av_plane_y(plane, p));
  }

  av_plane_path(plane, "sorted order", NULL, 0, false, NULL);
  av_plane_path(plane, "hull", corners(plane, &hull), hull.len, true, "done");
  av_set(t, "corners", av_int(hull.len));
  return hull;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "plane", av_get(input, "plane"));
  AvInts points = {0};
  const AvJson *list = av_get(input, "points");
  for (int k = 0; k < av_len(list); k++) {
    const AvJson *point = av_at(list, k);
    const char *label = name(points.len);
    const int added = av_plane_add_labelled(plane, av_at_real(point, 0), av_at_real(point, 1), label, "dot");
    av_push(&points, added);
  }
  graham_scan(plane, t, &points);
}

ALGOVIZ_TOPIC("geometry/graham-scan", run);

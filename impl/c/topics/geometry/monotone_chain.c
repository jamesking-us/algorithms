// Andrew's monotone chain: the convex hull from points sorted by x, as a lower and an upper chain.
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

// Walk the points in the given order, keeping only left turns: one half of the hull.
// A point popped here is ruled out, unless it is in `kept`, the half found before.
static AvInts chain(AvPlane *plane, AvTracer *t, const AvInts *order, const char *label, const AvInts *kept) {
  AvInts hull = {0};  // a stack: the last element is the top
  for (int k = 0; k < order->len; k++) {
    const int p = order->items[k];
    // While the walk does not turn left at the top of the stack, the top is not a corner: pop it.
    while (hull.len >= 2 && !turns_left(plane, t, hull.items[hull.len - 2], av_last(&hull), p)) {
      if (!av_ints_contains(kept, av_last(&hull))) av_plane_mark(plane, av_last(&hull), "rejected");
      hull.len--;
      av_plane_path(plane, label, corners(plane, &hull), hull.len, false, "active");
    }
    av_push(&hull, p);
    if (hull.len == 1) {
      av_plane_path(plane, label, corners(plane, &hull), hull.len, false, "active");
    } else {
      av_plane_extend(plane, label, av_plane_x(plane, p), av_plane_y(plane, p));
    }
  }
  av_plane_path(plane, label, corners(plane, &hull), hull.len, false, "done");
  return hull;
}

// A point with its sort key: x, then y, then its number.
typedef struct {
  double x;
  double y;
  int p;
} Keyed;

static int compare_keyed(const void *first, const void *second) {
  const Keyed *a = first;
  const Keyed *b = second;
  if (a->x != b->x) return a->x < b->x ? -1 : 1;
  if (a->y != b->y) return a->y < b->y ? -1 : 1;
  return (a->p > b->p) - (a->p < b->p);
}

// Return the corners of the convex hull, counter-clockwise from the leftmost point.
// The points must be distinct.
static AvInts monotone_chain(AvPlane *plane, AvTracer *t, const AvInts *points) {
  // Left to right, and bottom to top where x is the same. Every point has its own place.
  Keyed *keyed = AV_NEW(Keyed, points->len + 1);
  for (int k = 0; k < points->len; k++) {
    const int p = points->items[k];
    keyed[k] = (Keyed){av_plane_x(plane, p), av_plane_y(plane, p), p};
  }
  av_sort(keyed, points->len, sizeof keyed[0], compare_keyed);
  AvInts order = {0};
  for (int k = 0; k < points->len; k++) av_push(&order, keyed[k].p);
  av_plane_path(plane, "sorted order", corners(plane, &order), order.len, false, NULL);
  AvInts hull = {0};
  if (order.len <= 1) {
    hull = order;
  } else {
    // The lower hull, left to right; then the upper hull, right to left.
    const AvInts none = {0};
    const AvInts lower = chain(plane, t, &order, "lower hull", &none);
    av_plane_mark_all(plane, lower.items, lower.len, "done");
    // Points ruled out below may still be corners of the upper hull.
    AvInts left_out = {0};
    for (int k = 0; k < order.len; k++) {
      if (!av_ints_contains(&lower, order.items[k])) av_push(&left_out, order.items[k]);
    }
    if (left_out.len > 0) av_plane_mark_all(plane, left_out.items, left_out.len, "idle");
    AvInts backwards = {0};
    for (int k = order.len - 1; k >= 0; k--) av_push(&backwards, order.items[k]);
    const AvInts upper = chain(plane, t, &backwards, "upper hull", &lower);
    av_plane_mark_all(plane, upper.items, upper.len, "done");
    // Each chain ends where the other starts: drop the repeats.
    for (int k = 0; k < lower.len - 1; k++) av_push(&hull, lower.items[k]);
    for (int k = 0; k < upper.len - 1; k++) av_push(&hull, upper.items[k]);
    av_plane_path(plane, "lower hull", NULL, 0, false, NULL);
    av_plane_path(plane, "upper hull", NULL, 0, false, NULL);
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
  monotone_chain(plane, t, &points);
}

ALGOVIZ_TOPIC("geometry/monotone-chain", run);

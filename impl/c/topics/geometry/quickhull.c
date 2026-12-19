// Quickhull: the convex hull by divide and conquer, splitting at the point farthest from a line.
#include <stdbool.h>

#include "algoviz/topic.h"

// Point names: A, B, ..., Z, then A1, B1, ...
static const char *name(int i) {
  char letter = (char)('A' + i % 26);
  return i < 26 ? av_format("%c", letter) : av_format("%c%d", letter, i / 26);
}

// Twice the signed area of the triangle o, a, b. Positive when b lies to the left of the line
// from o through a, negative when it lies to the right, zero when the three points lie on one line.
static double cross(const AvPlane *plane, int o, int a, int b) {
  const double ax = av_plane_x(plane, a) - av_plane_x(plane, o);
  const double ay = av_plane_y(plane, a) - av_plane_y(plane, o);
  const double bx = av_plane_x(plane, b) - av_plane_x(plane, o);
  const double by = av_plane_y(plane, b) - av_plane_y(plane, o);
  return ax * by - ay * bx;
}

// How far r lies in the direction from p to q, times the length of pq: a dot product.
static double along(const AvPlane *plane, int p, int q, int r) {
  return (av_plane_x(plane, r) - av_plane_x(plane, p)) * (av_plane_x(plane, q) - av_plane_x(plane, p)) +
         (av_plane_y(plane, r) - av_plane_y(plane, p)) * (av_plane_y(plane, q) - av_plane_y(plane, p));
}

// The points strictly to the right of the line from p to q.
static AvInts right_of(const AvPlane *plane, int p, int q, const AvInts *points) {
  AvInts right = {0};
  for (int k = 0; k < points->len; k++) {
    const int r = points->items[k];
    if (cross(plane, p, q, r) < 0) av_push(&right, r);
  }
  return right;
}

// Where the points are, for drawing a line through them: x0, y0, x1, y1, ...
static double *corners(const AvPlane *plane, const int *points, int n) {
  double *positions = AV_NEW(double, 2 * n + 1);
  for (int k = 0; k < n; k++) {
    positions[2 * k] = av_plane_x(plane, points[k]);
    positions[2 * k + 1] = av_plane_y(plane, points[k]);
  }
  return positions;
}

// Builds the hull as a counter-clockwise list of corners, inserting each new corner where it belongs.
typedef struct {
  AvPlane *plane;
  AvTracer *t;
  AvInts hull;
  int discarded;
} Quickhull;

// Find the corners between p and q. `outside` holds the points right of p -> q, beyond the hull so far.
static void find_corners(Quickhull *search, int p, int q, const AvInts *outside) {
  if (outside->len == 0) return;  // p -> q is an edge of the hull
  AvPlane *plane = search->plane;
  av_enter_with(search->t, "find", {"p", av_str(name(p))}, {"q", av_str(name(q))});
  av_plane_path(plane, "dividing line", corners(plane, ((const int[]){p, q}), 2), 2, false, "pivot");
  // The point farthest from the line. The cross product is its distance times |pq|, so no
  // square root is needed. On a tie, the one nearer p: a corner, not a point between two.
  int far = outside->items[0];
  for (int k = 1; k < outside->len; k++) {
    const int r = outside->items[k];
    av_plane_pair(plane, far, r);
    const double gain = cross(plane, q, p, r) - cross(plane, q, p, far);
    if (gain > 0 || (gain == 0 && along(plane, p, q, r) < along(plane, p, q, far))) far = r;
  }
  av_plane_mark(plane, far, "done");
  av_insert(&search->hull, av_ints_index(&search->hull, p) + 1, far);
  av_plane_path(plane, "hull", corners(plane, search->hull.items, search->hull.len), search->hull.len, true, "active");

  // Nothing inside the triangle p, far, q can be a corner. Everything else lies beyond one
  // of its two outer sides, and is searched from that side.
  av_plane_path(plane, "triangle", corners(plane, ((const int[]){p, far, q}), 3), 3, true, "frontier");
  const AvInts first = right_of(plane, p, far, outside);
  const AvInts second = right_of(plane, far, q, outside);
  AvInts inside = {0};
  for (int k = 0; k < outside->len; k++) {
    const int r = outside->items[k];
    if (r != far && !av_ints_contains(&first, r) && !av_ints_contains(&second, r)) av_push(&inside, r);
  }
  if (inside.len > 0) {
    av_plane_mark_all(plane, inside.items, inside.len, "rejected");
    search->discarded += inside.len;
    av_set(search->t, "discarded", av_int(search->discarded));
  }
  av_plane_path(plane, "triangle", NULL, 0, false, NULL);
  find_corners(search, p, far, &first);
  find_corners(search, far, q, &second);
  av_exit(search->t);
}

// Return the corners of the convex hull, counter-clockwise from the leftmost point.
// The points must be distinct.
static AvInts quickhull(AvPlane *plane, AvTracer *t, const AvInts *points) {
  // The leftmost and the rightmost point (the lowest and the highest on a tie) are corners.
  int a = points->items[0];
  int b = points->items[0];
  for (int k = 0; k < points->len; k++) {
    const int p = points->items[k];
    if (av_plane_x(plane, p) < av_plane_x(plane, a) ||
        (av_plane_x(plane, p) == av_plane_x(plane, a) && av_plane_y(plane, p) < av_plane_y(plane, a)))
      a = p;
    if (av_plane_x(plane, p) > av_plane_x(plane, b) ||
        (av_plane_x(plane, p) == av_plane_x(plane, b) && av_plane_y(plane, p) > av_plane_y(plane, b)))
      b = p;
  }
  Quickhull search = {plane, t, {0}, 0};
  av_push(&search.hull, a);
  av_plane_mark(plane, a, "done");
  if (b != a) {
    av_push(&search.hull, b);
    av_plane_mark(plane, b, "done");
    av_plane_path(plane, "hull", corners(plane, search.hull.items, search.hull.len), search.hull.len, true, "active");
    // The line from a to b splits the rest: below it, then above it on the way back.
    const AvInts below = right_of(plane, a, b, points);
    const AvInts above = right_of(plane, b, a, points);
    AvInts between = {0};
    for (int k = 0; k < points->len; k++) {
      const int r = points->items[k];
      if (r != a && r != b && !av_ints_contains(&below, r) && !av_ints_contains(&above, r)) av_push(&between, r);
    }
    if (between.len > 0) {
      av_plane_mark_all(plane, between.items, between.len, "rejected");  // on the line itself, between two corners
      search.discarded = between.len;
      av_set(t, "discarded", av_int(search.discarded));
    }
    find_corners(&search, a, b, &below);
    find_corners(&search, b, a, &above);
    av_plane_path(plane, "dividing line", NULL, 0, false, NULL);
  }
  av_plane_path(plane, "hull", corners(plane, search.hull.items, search.hull.len), search.hull.len, true, "done");
  av_set(t, "corners", av_int(search.hull.len));
  return search.hull;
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
  quickhull(plane, t, &points);
}

ALGOVIZ_TOPIC("geometry/quickhull", run);

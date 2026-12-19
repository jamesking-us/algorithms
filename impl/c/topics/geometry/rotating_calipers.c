// Rotating calipers: the diameter of a convex polygon, from its antipodal pairs of corners.
#include "algoviz/topic.h"

static const double REACH = 64;  // how many edge lengths a caliper line runs each way: far past the picture

// Point names: A, B, ..., Z, then A1, B1, ...
static const char *name(int i) {
  char letter = (char)('A' + i % 26);
  return i < 26 ? av_format("%c", letter) : av_format("%c%d", letter, i / 26);
}

// Twice the signed area of the triangle o, a, b: positive when b is left of the line o -> a.
// For a fixed o and a it grows with b's distance from that line, so it compares distances
// without a square root.
static double cross(const AvPlane *plane, int o, int a, int b) {
  const double ax = av_plane_x(plane, a) - av_plane_x(plane, o);
  const double ay = av_plane_y(plane, a) - av_plane_y(plane, o);
  const double bx = av_plane_x(plane, b) - av_plane_x(plane, o);
  const double by = av_plane_y(plane, b) - av_plane_y(plane, o);
  return ax * by - ay * bx;
}

// The squared distance between two points: enough to tell which of two is farther.
static double distance2(const AvPlane *plane, int a, int b) {
  const double dx = av_plane_x(plane, b) - av_plane_x(plane, a);
  const double dy = av_plane_y(plane, b) - av_plane_y(plane, a);
  return dx * dx + dy * dy;
}

// Finds the two corners of a convex polygon that are farthest apart.
typedef struct {
  AvPlane *plane;
  AvTracer *t;
  double best;  // the largest squared distance measured so far
  int pair[2];
  int measured;
} Calipers;

// Measure one antipodal pair, and remember it if it is the farthest so far.
static void measure(Calipers *calipers, int a, int b) {
  AvPlane *plane = calipers->plane;
  av_plane_pair(plane, a, b);
  const double squared = distance2(plane, a, b);
  calipers->measured++;
  av_set(calipers->t, "pairs measured", av_int(calipers->measured));
  if (squared > calipers->best) {
    calipers->best = squared;
    calipers->pair[0] = a;
    calipers->pair[1] = b;
    av_plane_path(plane, "farthest pair",
                  ((double[]){av_plane_x(plane, a), av_plane_y(plane, a), av_plane_x(plane, b), av_plane_y(plane, b)}),
                  2, false, "path");
    av_set(calipers->t, "best d²", av_real(squared));
  }
}

// Draw a line through point `through`, parallel to the edge from i to j.
static void caliper(Calipers *calipers, const char *label, int through, int i, int j) {
  AvPlane *plane = calipers->plane;
  const double dx = av_plane_x(plane, j) - av_plane_x(plane, i);
  const double dy = av_plane_y(plane, j) - av_plane_y(plane, i);
  const double x = av_plane_x(plane, through);
  const double y = av_plane_y(plane, through);
  av_plane_path(plane, label, ((double[]){x - REACH * dx, y - REACH * dy, x + REACH * dx, y + REACH * dy}), 2, false,
                "pivot");
}

// The corners 0 .. n-1 must be in counter-clockwise order, with no three on one line.
static void diameter(Calipers *calipers, int n) {
  if (n == 2) measure(calipers, 0, 1);
  if (n <= 2) return;
  AvPlane *plane = calipers->plane;
  int j = 2;  // the first corner past the edge from 0 to 1
  av_plane_mark(plane, j, "active");
  for (int i = 0; i < n; i++) {
    const int k = (i + 1) % n;
    // One caliper lies along the edge i -> k. Turn the other round to the corner farthest
    // from that edge: the next corner is farther exactly when its triangle is larger.
    caliper(calipers, "caliper", i, i, k);
    caliper(calipers, "opposite caliper", j, i, k);
    while (cross(plane, i, k, (j + 1) % n) > cross(plane, i, k, j)) {
      av_plane_mark(plane, j, "idle");
      j = (j + 1) % n;
      av_plane_mark(plane, j, "active");
      caliper(calipers, "opposite caliper", j, i, k);
    }
    // j is antipodal to both ends of the edge: the two calipers touch them.
    measure(calipers, i, j);
    measure(calipers, k, j);
  }
  av_plane_mark(plane, j, "idle");
  av_plane_path(plane, "caliper", NULL, 0, false, NULL);
  av_plane_path(plane, "opposite caliper", NULL, 0, false, NULL);
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "plane", av_get(input, "plane"));
  const AvJson *polygon = av_get(input, "polygon");
  const int n = av_len(polygon);
  double *outline = AV_NEW(double, 2 * n + 1);
  for (int i = 0; i < n; i++) {
    const AvJson *corner = av_at(polygon, i);
    av_plane_add_labelled(plane, av_at_real(corner, 0), av_at_real(corner, 1), name(i), "dot");
    outline[2 * i] = av_at_real(corner, 0);
    outline[2 * i + 1] = av_at_real(corner, 1);
  }
  av_plane_path(plane, "polygon", outline, n, true, NULL);
  Calipers calipers = {plane, t, -1, {-1, -1}, 0};
  diameter(&calipers, n);
  if (calipers.pair[0] >= 0) av_plane_mark_all(plane, calipers.pair, 2, "path");
}

ALGOVIZ_TOPIC("geometry/rotating-calipers", run);

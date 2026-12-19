// Jarvis march (gift wrapping): the convex hull of a set of points, found one corner at a time.
#include <stdbool.h>

#include "algoviz/topic.h"

// Point names: A, B, ..., Z, then A1, B1, ...
static const char *name(int i) {
  char letter = (char)('A' + i % 26);
  return i < 26 ? av_format("%c", letter) : av_format("%c%d", letter, i / 26);
}

// Twice the signed area of the triangle o, a, b. Positive when b lies to the left of the line from
// o through a, negative when it lies to the right, zero when the three points lie on one line.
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

// The leftmost point, and the lowest of those if several are equally far left. It is always a corner.
static int leftmost(const AvPlane *plane, const AvInts *points) {
  int best = points->items[0];
  for (int k = 0; k < points->len; k++) {
    const int p = points->items[k];
    if (av_plane_x(plane, p) < av_plane_x(plane, best) ||
        (av_plane_x(plane, p) == av_plane_x(plane, best) && av_plane_y(plane, p) < av_plane_y(plane, best))) {
      best = p;
    }
  }
  return best;
}

// The two ends of the segment from a to b, for drawing it: x0, y0, x1, y1.
static double *edge(const AvPlane *plane, int a, int b) {
  double *ends = AV_NEW(double, 4);
  ends[0] = av_plane_x(plane, a);
  ends[1] = av_plane_y(plane, a);
  ends[2] = av_plane_x(plane, b);
  ends[3] = av_plane_y(plane, b);
  return ends;
}

// Return the corners of the convex hull, counter-clockwise from the leftmost point.
// The points must be distinct.
static AvInts jarvis_march(AvPlane *plane, AvTracer *t, const AvInts *points) {
  const int start = leftmost(plane, points);
  AvInts hull = {0};
  av_push(&hull, start);
  av_plane_mark(plane, start, "done");
  av_plane_path(plane, "hull", ((double[]){av_plane_x(plane, start), av_plane_y(plane, start)}), 1, false, "done");
  int tests = 0;
  int current = start;
  while (points->len > 1) {
    // Guess any other point, then let every point to the right of the guessed edge replace the guess.
    int candidate = points->items[0] != current ? points->items[0] : points->items[1];
    av_plane_path(plane, "candidate edge", edge(plane, current, candidate), 2, false, "active");
    for (int k = 0; k < points->len; k++) {
      const int q = points->items[k];
      if (q == current || q == candidate) continue;
      av_plane_pair(plane, candidate, q);
      const double turn = cross(plane, current, candidate, q);
      tests++;
      // On the same line the farther point wins: the nearer one is on the edge, not a corner.
      const bool farther = distance2(plane, current, q) > distance2(plane, current, candidate);
      if (turn < 0 || (turn == 0 && farther)) {
        candidate = q;
        av_plane_path(plane, "candidate edge", edge(plane, current, candidate), 2, false, "active");
      }
    }
    // Nothing lies to the right of this edge, so it is an edge of the hull.
    av_set(t, "turn tests", av_int(tests));
    av_plane_extend(plane, "hull", av_plane_x(plane, candidate), av_plane_y(plane, candidate));
    if (candidate == start) break;  // wrapped all the way round
    av_push(&hull, candidate);
    av_plane_mark(plane, candidate, "done");
    current = candidate;
  }
  av_plane_path(plane, "candidate edge", NULL, 0, false, NULL);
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
  jarvis_march(plane, t, &points);
}

ALGOVIZ_TOPIC("geometry/jarvis-march", run);

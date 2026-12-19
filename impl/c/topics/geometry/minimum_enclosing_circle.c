// Welzl's algorithm: the smallest circle around a set of points, in expected linear time.
//
// The points are shuffled, then added one at a time. A point outside the circle so far must lie on
// the new circle, which is found by the same method with that point held on the boundary. Every
// decision is exact: coordinates are whole numbers, and "inside the circle" is the sign of an
// integer determinant. The centre and radius are fractions, turned into floating point only to be
// drawn.
#include <stdbool.h>
#include <stdint.h>

#include "algoviz/topic.h"

enum { STEPS = 48 };  // corners of the polygon drawn for a circle
static const double TURN = 6.283185307179586 / STEPS;

// A circle around (cx, cy) through (px, py), as a polygon of STEPS corners: no square root is needed.
static double *circle(double cx, double cy, double px, double py) {
  const double dx = px - cx;
  const double dy = py - cy;
  double *corners = AV_NEW(double, 2 * STEPS);
  for (int k = 0; k < STEPS; k++) {
    const double c = av_cos(k * TURN);
    const double s = av_sin(k * TURN);
    corners[2 * k] = cx + (dx * c - dy * s);
    corners[2 * k + 1] = cy + (dx * s + dy * c);
  }
  return corners;
}

// The circle is kept as the one, two or three points that lie on it. One point: a circle of
// radius zero. Two: the circle with them at the ends of a diameter. Three: the circle through
// all of them.
typedef struct {
  AvPlane *plane;
  AvTracer *t;
  const int64_t *xs;
  const int64_t *ys;
  int boundary[3];
  int size;    // how many points are in boundary
  bool shown;  // is a circle on screen?
} Welzl;

static int64_t x(const Welzl *w, int p) { return w->xs[p]; }
static int64_t y(const Welzl *w, int p) { return w->ys[p]; }

static void set_boundary(Welzl *w, int size, int a, int b, int c) {
  w->size = size;
  w->boundary[0] = a;
  w->boundary[1] = b;
  w->boundary[2] = c;
}

// The squared distance between two points.
static int64_t distance2(const Welzl *w, int a, int b) {
  const int64_t dx = x(w, b) - x(w, a);
  const int64_t dy = y(w, b) - y(w, a);
  return dx * dx + dy * dy;
}

// Positive when a, b, c run counter-clockwise, negative when clockwise.
static int64_t orientation(const Welzl *w, int a, int b, int c) {
  return (x(w, b) - x(w, a)) * (y(w, c) - y(w, a)) - (y(w, b) - y(w, a)) * (x(w, c) - x(w, a));
}

// Positive when d is inside the circle through a, b, c (counter-clockwise), negative outside.
// The 3-by-3 determinant of the rows (x - dx, y - dy, (x - dx)^2 + (y - dy)^2).
static int64_t in_circle(const Welzl *w, int a, int b, int c, int d) {
  const int64_t adx = x(w, a) - x(w, d);
  const int64_t ady = y(w, a) - y(w, d);
  const int64_t bdx = x(w, b) - x(w, d);
  const int64_t bdy = y(w, b) - y(w, d);
  const int64_t cdx = x(w, c) - x(w, d);
  const int64_t cdy = y(w, c) - y(w, d);
  const int64_t ad = adx * adx + ady * ady;
  const int64_t bd = bdx * bdx + bdy * bdy;
  const int64_t cd = cdx * cdx + cdy * cdy;
  return adx * (bdy * cd - cdy * bd) - ady * (bdx * cd - cdx * bd) + ad * (bdx * cdy - cdx * bdy);
}

// Is p inside the circle, or on it?
static bool circle_contains(const Welzl *w, int p) {
  if (w->size == 1) {
    const int a = w->boundary[0];
    return x(w, p) == x(w, a) && y(w, p) == y(w, a);
  }
  if (w->size == 2) {
    // Inside the circle on the diameter ab exactly when a and b are seen at a right angle or more.
    const int a = w->boundary[0];
    const int b = w->boundary[1];
    return (x(w, p) - x(w, a)) * (x(w, p) - x(w, b)) + (y(w, p) - y(w, a)) * (y(w, p) - y(w, b)) <= 0;
  }
  const int a = w->boundary[0];
  const int b = w->boundary[1];
  const int c = w->boundary[2];
  const int64_t side = in_circle(w, a, b, c, p);
  return orientation(w, a, b, c) > 0 ? side >= 0 : side <= 0;
}

// Test one point, and show the answer.
static bool test(Welzl *w, int p) {
  av_plane_probe(w->plane, p);
  const bool inside = circle_contains(w, p);
  av_set(w->t, "test", av_str(av_format("%d%s", p + 1, inside ? " is inside" : " is outside")));
  return inside;
}

// Show the circle through the boundary points, and its squared radius.
static void draw(Welzl *w, const char *state) {
  const int a = w->boundary[0];
  if (w->size == 1) {
    if (w->shown) {
      av_plane_path(w->plane, "circle", NULL, 0, false, NULL);  // it shrinks to the single point
      w->shown = false;
    }
    av_set(w->t, "radius²", av_int(0));
    return;
  }
  double cx = 0;
  double cy = 0;
  double radius2 = 0;
  if (w->size == 2) {
    const int b = w->boundary[1];
    cx = (double)(x(w, a) + x(w, b)) / 2;
    cy = (double)(y(w, a) + y(w, b)) / 2;
    radius2 = (double)distance2(w, a, b) / 4;
  } else {
    const int b = w->boundary[1];
    const int c = w->boundary[2];
    // The circumcentre: two exact fractions, one division each.
    const int64_t d = 2 * (x(w, a) * (y(w, b) - y(w, c)) + x(w, b) * (y(w, c) - y(w, a)) + x(w, c) * (y(w, a) - y(w, b)));
    const int64_t a2 = x(w, a) * x(w, a) + y(w, a) * y(w, a);
    const int64_t b2 = x(w, b) * x(w, b) + y(w, b) * y(w, b);
    const int64_t c2 = x(w, c) * x(w, c) + y(w, c) * y(w, c);
    const int64_t ux = a2 * (y(w, b) - y(w, c)) + b2 * (y(w, c) - y(w, a)) + c2 * (y(w, a) - y(w, b));
    const int64_t uy = a2 * (x(w, c) - x(w, b)) + b2 * (x(w, a) - x(w, c)) + c2 * (x(w, b) - x(w, a));
    cx = (double)ux / (double)d;
    cy = (double)uy / (double)d;
    // The radius is |ab| |bc| |ca| / d, so its square is one exact fraction too.
    const int64_t product = distance2(w, a, b) * distance2(w, b, c) * distance2(w, c, a);
    radius2 = (double)product / (double)(d * d);
  }
  av_plane_path(w->plane, "circle", circle(cx, cy, (double)x(w, a), (double)y(w, a)), STEPS, true, state);
  w->shown = true;
  av_set(w->t, "radius²", av_real(radius2));
}

// Return the one, two or three of the points 0 .. n-1 that lie on their smallest circle (in w->boundary).
static int solve(Welzl *w, int n) {
  AvPlane *plane = w->plane;
  set_boundary(w, 1, 0, -1, -1);
  draw(w, "active");
  av_plane_mark(plane, 0, "visited");
  for (int i = 1; i < n; i++) {
    if (!test(w, i)) {
      // i is outside the smallest circle of the points before it, so it lies on the
      // smallest circle of them all. Start again with i held on the boundary.
      av_plane_mark(plane, i, "pivot");
      set_boundary(w, 1, i, -1, -1);
      draw(w, "active");
      for (int j = 0; j < i; j++) {
        if (!test(w, j)) {
          // Now i and j are both on the boundary.
          av_plane_mark(plane, j, "pivot");
          set_boundary(w, 2, i, j, -1);
          draw(w, "active");
          for (int k = 0; k < j; k++) {
            if (!test(w, k)) {
              // Three points fix the circle.
              set_boundary(w, 3, i, j, k);
              draw(w, "active");
            }
          }
          av_plane_mark(plane, j, "visited");
        }
      }
    }
    av_plane_mark(plane, i, "visited");
  }
  draw(w, "done");
  return w->size;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "pivot", "Held on the circle");
  av_legend(t, "visited", "Added");
  // Shuffle first, then number the points in the order they will be added.
  const AvJson *points = av_get(input, "points");
  const int n = av_len(points);
  int *order = AV_NEW(int, n + 1);
  for (int i = 0; i < n; i++) order[i] = i;
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  av_prng_shuffle(&prng, order, n);
  AvPlane *plane = av_plane(t, "plane", av_get(input, "plane"));
  int64_t *xs = AV_NEW(int64_t, n + 1);
  int64_t *ys = AV_NEW(int64_t, n + 1);
  for (int k = 0; k < n; k++) {
    const AvJson *point = av_at(points, order[k]);
    xs[k] = av_at_int(point, 0);
    ys[k] = av_at_int(point, 1);
    av_plane_add_labelled(plane, (double)xs[k], (double)ys[k], av_format("%d", k + 1), "dot");
  }
  av_note(t, "The points are shuffled, and numbered in the order they are added");
  Welzl search = {plane, t, xs, ys, {0, -1, -1}, 1, false};
  const int size = solve(&search, n);
  av_plane_mark_all(plane, search.boundary, size, "path");
}

ALGOVIZ_TOPIC("geometry/minimum-enclosing-circle", run);

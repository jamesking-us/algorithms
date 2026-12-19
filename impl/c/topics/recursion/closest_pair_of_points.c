// Closest pair of points by divide and conquer: split with a line, solve each side, check a strip.
#include "algoviz/topic.h"

// A square root by Newton's iteration, used only to draw the strip at its true width. The search
// itself never needs one. It is written out, with a fixed number of steps, so that all four
// languages of this site compute exactly the same number.
static double square_root(double value) {
  if (value <= 0.0) return 0.0;
  double root = (value + 1.0) / 2.0;  // never below the true root
  for (int step = 0; step < 40; step++) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

// Merge two lists of points that are each in order of y, as merge sort does.
static AvInts merge_by_y(const AvPlane *plane, const AvInts *low, const AvInts *high) {
  AvInts merged = {0};
  int i = 0;
  int j = 0;
  while (i < low->len && j < high->len) {
    if (av_plane_y(plane, high->items[j]) < av_plane_y(plane, low->items[i])) {
      av_push(&merged, high->items[j++]);
    } else {
      av_push(&merged, low->items[i++]);
    }
  }
  for (; i < low->len; i++) av_push(&merged, low->items[i]);
  for (; j < high->len; j++) av_push(&merged, high->items[j]);
  return merged;
}

// Finds the two points of a plane that are nearest to each other.
//
// The points are numbered from left to right, so points lo..hi are a vertical slab of the plane.
// Distances are kept squared: the smaller of two squares belongs to the smaller of two distances,
// so no square root is needed to compare them.
typedef struct {
  AvPlane *plane;
  AvTracer *t;
  double best;      // the smallest squared distance measured so far
  int pair[2];      // the two points that are that far apart
} ClosestPair;

// Measure one pair, and remember it if it is the closest so far.
static void measure(ClosestPair *s, int a, int b) {
  AvPlane *plane = s->plane;
  av_plane_pair(plane, a, b);
  const double dx = av_plane_x(plane, b) - av_plane_x(plane, a);
  const double dy = av_plane_y(plane, b) - av_plane_y(plane, a);
  const double squared = dx * dx + dy * dy;
  if (squared < s->best) {
    s->best = squared;
    s->pair[0] = a;
    s->pair[1] = b;
    const double xy[] = {av_plane_x(plane, a), av_plane_y(plane, a), av_plane_x(plane, b), av_plane_y(plane, b)};
    av_plane_path(plane, "closest pair", xy, 2, false, "path");
    av_set(s->t, "best squared distance", av_real(squared));
  }
}

// Show the vertical line that divides the slab being solved.
static void draw_line(ClosestPair *s, double x) {
  const double xy[] = {x, av_plane_y_min(s->plane), x, av_plane_y_max(s->plane)};
  av_plane_path(s->plane, "dividing line", xy, 2, false, "pivot");
}

// Show the strip around the dividing line as a box from the bottom of the plane to the top.
static void draw_strip(ClosestPair *s, double west, double east) {
  const double low = av_plane_y_min(s->plane);
  const double high = av_plane_y_max(s->plane);
  const double xy[] = {west, low, east, low, east, high, west, high};
  av_plane_path(s->plane, "strip", xy, 4, true, "frontier");
}

static const AvPlane *sorting_plane;  // the plane whose points by_y_order compares

static int by_y_order(const void *a, const void *b) {
  double ya = av_plane_y(sorting_plane, *(const int *)a);
  double yb = av_plane_y(sorting_plane, *(const int *)b);
  return (ya > yb) - (ya < yb);
}

// Find the closest pair among points lo..hi. Return those points in order of y.
static AvInts solve(ClosestPair *s, int lo, int hi) {
  AvPlane *plane = s->plane;
  av_enter_with(s->t, "closest", {"lo", av_int(lo)}, {"hi", av_int(hi)});
  if (hi - lo < 3) {
    // Two or three points: measure every pair.
    for (int a = lo; a <= hi; a++) {
      for (int b = a + 1; b <= hi; b++) {
        measure(s, a, b);
      }
    }
    AvInts by_y = {0};
    for (int p = lo; p <= hi; p++) av_push(&by_y, p);
    sorting_plane = plane;
    av_sort(by_y.items, by_y.len, sizeof by_y.items[0], by_y_order);
    av_exit(s->t);
    return by_y;
  }

  // Divide: a vertical line between the two middle points.
  const int mid = (lo + hi) / 2;
  const double line = (av_plane_x(plane, mid) + av_plane_x(plane, mid + 1)) / 2.0;
  draw_line(s, line);
  const AvInts left = solve(s, lo, mid);
  const AvInts right = solve(s, mid + 1, hi);
  AvInts by_y = merge_by_y(plane, &left, &right);

  // Combine: a closer pair with one point on each side lies within the best distance of the line.
  draw_line(s, line);
  const double reach = square_root(s->best);
  const double west = line - reach > av_plane_x(plane, lo) ? line - reach : av_plane_x(plane, lo);
  const double east = line + reach < av_plane_x(plane, hi) ? line + reach : av_plane_x(plane, hi);
  draw_strip(s, west, east);
  AvInts strip = {0};
  for (int k = 0; k < by_y.len; k++) {
    int p = by_y.items[k];
    if ((av_plane_x(plane, p) - line) * (av_plane_x(plane, p) - line) < s->best) av_push(&strip, p);
  }
  if (strip.len >= 2) {
    av_plane_mark_all(plane, strip.items, strip.len, "active");
    for (int i = 0; i < strip.len; i++) {
      // Going up the strip, stop at the first point too far above: the rest are farther still.
      for (int j = i + 1; j < strip.len; j++) {
        const double rise = av_plane_y(plane, strip.items[j]) - av_plane_y(plane, strip.items[i]);
        if (rise * rise >= s->best) break;
        measure(s, strip.items[i], strip.items[j]);
      }
    }
    av_plane_mark_all(plane, strip.items, strip.len, "idle");
  }
  av_exit(s->t);
  return by_y;
}

// Return the closest two of the points 0..count-1, which must be numbered from left to right.
static ClosestPair closest_pair(AvPlane *plane, AvTracer *t, int count) {
  ClosestPair search = {plane, t, INFINITY, {-1, -1}};
  if (count >= 2) {
    solve(&search, 0, count - 1);
    av_plane_path(plane, "dividing line", NULL, 0, false, NULL);
    av_plane_path(plane, "strip", NULL, 0, false, NULL);
    av_plane_mark(plane, search.pair[0], "path");
    av_plane_mark(plane, search.pair[1], "path");
  }
  return search;
}

typedef struct {
  double x;
  double y;
} Point;

static int by_x_then_y(const void *a, const void *b) {
  const Point *p = a;
  const Point *q = b;
  if (p->x != q->x) return (p->x > q->x) - (p->x < q->x);
  return (p->y > q->y) - (p->y < q->y);
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "plane", av_get(input, "plane"));
  // Sort by x first (by y where x is equal), so that a range of point numbers is a vertical slab.
  const AvJson *list = av_get(input, "points");
  const int count = av_len(list);
  Point *points = AV_NEW(Point, count);
  for (int i = 0; i < count; i++) {
    const AvJson *point = av_at(list, i);
    points[i] = (Point){av_at_real(point, 0), av_at_real(point, 1)};
  }
  av_sort(points, count, sizeof points[0], by_x_then_y);
  for (int i = 0; i < count; i++) {
    av_plane_add_labelled(plane, points[i].x, points[i].y, av_format("%d", i), "dot");
  }
  av_note(t, "Points are numbered left to right. Distances are compared squared, so no square root is needed");
  closest_pair(plane, t, count);
}

ALGOVIZ_TOPIC("recursion/closest-pair-of-points", run);

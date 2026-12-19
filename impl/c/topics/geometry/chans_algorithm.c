// Chan's algorithm: the convex hull in O(n log h) time, for h corners, by guessing h.
//
// Guess that the hull has at most m corners. Split the points into groups of m, find each group's
// hull by Graham scan, and then wrap the whole set as Jarvis march does, but over the small hulls:
// the next corner is the best of one tangent per small hull, and each tangent is found by binary
// search. If m wrapping steps do not get back to the start, the guess was too small: square it.
#include <stdbool.h>

#include "algoviz/topic.h"

typedef AV_VEC(AvInts) IntLists;

// Point names: A, B, ..., Z, then A1, B1, ...
static const char *name(int i) {
  char letter = (char)('A' + i % 26);
  return i < 26 ? av_format("%c", letter) : av_format("%c%d", letter, i / 26);
}

// Twice the signed area of o, a, b: positive when o -> a -> b turns left, zero when they are in line.
static double cross(const AvPlane *plane, int o, int a, int b) {
  const double ax = av_plane_x(plane, a) - av_plane_x(plane, o);
  const double ay = av_plane_y(plane, a) - av_plane_y(plane, o);
  const double bx = av_plane_x(plane, b) - av_plane_x(plane, o);
  const double by = av_plane_y(plane, b) - av_plane_y(plane, o);
  return ax * by - ay * bx;
}

static double distance2(const AvPlane *plane, int a, int b) {
  const double dx = av_plane_x(plane, b) - av_plane_x(plane, a);
  const double dy = av_plane_y(plane, b) - av_plane_y(plane, a);
  return dx * dx + dy * dy;
}

// The lowest point, the leftmost of those if several are equally low. It is always a corner.
static int lowest(const AvPlane *plane, const AvInts *points) {
  int best = points->items[0];
  for (int k = 1; k < points->len; k++) {
    const int p = points->items[k];
    if (av_plane_y(plane, p) < av_plane_y(plane, best) ||
        (av_plane_y(plane, p) == av_plane_y(plane, best) && av_plane_x(plane, p) < av_plane_x(plane, best)))
      best = p;
  }
  return best;
}

// A point as the pivot sees it: how far across and up it is from the pivot.
typedef struct {
  double dx;
  double dy;
  int p;
} Seen;

// Counter-clockwise around the pivot; in line, the nearer first.
static int by_angle(const void *first, const void *second) {
  const Seen *a = first;
  const Seen *b = second;
  const double turn = a->dx * b->dy - a->dy * b->dx;
  if (turn != 0) return turn > 0 ? -1 : 1;
  const double near = a->dx * a->dx + a->dy * a->dy;
  const double far = b->dx * b->dx + b->dy * b->dy;
  if (near != far) return near < far ? -1 : 1;
  return (a->p > b->p) - (a->p < b->p);
}

// The corners of the hull of a few points, counter-clockwise from the lowest (see Graham scan).
static AvInts graham_scan(const AvPlane *plane, const AvInts *points) {
  const int pivot = lowest(plane, points);
  Seen *rest = AV_NEW(Seen, points->len + 1);
  int count = 0;
  for (int k = 0; k < points->len; k++) {
    const int p = points->items[k];
    if (p != pivot) {
      rest[count++] = (Seen){av_plane_x(plane, p) - av_plane_x(plane, pivot),
                             av_plane_y(plane, p) - av_plane_y(plane, pivot), p};
    }
  }
  av_sort(rest, count, sizeof rest[0], by_angle);
  AvInts hull = {0};
  av_push(&hull, pivot);
  for (int k = 0; k < count; k++) {
    const int p = rest[k].p;
    while (hull.len >= 2 && cross(plane, hull.items[hull.len - 2], av_last(&hull), p) <= 0) hull.len--;
    av_push(&hull, p);
  }
  return hull;
}

// Seen from p, is a a better next corner than b? It is if b lies to its left, or in line but nearer.
static bool better(const AvPlane *plane, int p, int a, int b) {
  const double turn = cross(plane, p, a, b);
  return turn > 0 || (turn == 0 && distance2(plane, p, a) > distance2(plane, p, b));
}

// Does the step from corner i to corner i+1 of the hull go downhill, seen from p?
static bool falls(const AvPlane *plane, const AvInts *hull, int p, int i) {
  const int n = hull->len;
  return better(plane, p, hull->items[(i + 1) % n], hull->items[i]);
}

// The corner q of a small hull with the whole hull to the left of p -> q, by binary search.
//
// Walking round the hull, the corners get better (seen from p) up to the tangent and then
// worse: a single valley. Whether a step from corner i to i+1 goes downhill, together with
// whether i beats corner 0, says on which side of the tangent i lies.
static int tangent(AvPlane *plane, const AvInts *hull, int p) {
  const int n = hull->len;
  const int at = av_ints_index(hull, p);
  if (at >= 0) {  // p is a corner of this hull: the next corner round is the tangent
    return hull->items[(at + 1) % n];
  }
  const bool starts_falling = falls(plane, hull, p, 0);
  int lo = 1;  // find the first corner from 1 on that is at or past the tangent; n stands for corner 0
  int hi = n;
  while (lo < hi) {
    const int mid = (lo + hi) / 2;
    av_plane_pair(plane, p, hull->items[mid]);
    bool past;
    if (starts_falling) {
      past = !(falls(plane, hull, p, mid) && better(plane, p, hull->items[mid], hull->items[0]));
    } else {
      past = !falls(plane, hull, p, mid) && better(plane, p, hull->items[mid], hull->items[0]);
    }
    if (past) {
      hi = mid;
    } else {
      lo = mid + 1;
    }
  }
  return hull->items[lo % n];
}

// Where the points are: x0, y0, x1, y1, ...
static double *positions(const AvPlane *plane, const AvInts *points) {
  double *out = AV_NEW(double, 2 * points->len + 1);
  for (int k = 0; k < points->len; k++) {
    out[2 * k] = av_plane_x(plane, points->items[k]);
    out[2 * k + 1] = av_plane_y(plane, points->items[k]);
  }
  return out;
}

// Return the corners of the convex hull, counter-clockwise from the lowest point.
static AvInts chans_algorithm(AvPlane *plane, AvTracer *t, const AvInts *points) {
  const int n = points->len;
  const int start = lowest(plane, points);
  long long m = 4;
  int attempt = 1;
  while (true) {
    m = m < n ? m : n;
    av_set(t, "attempt", av_int(attempt));
    av_set(t, "m", av_int(m));
    // Split into groups of m points, in input order, and find the hull of each group.
    IntLists groups = {0};
    for (int k = 0; k < n; k += (int)m) {
      AvInts group = {0};
      const long long end = k + m < n ? k + m : n;
      for (int i = k; i < end; i++) av_push(&group, points->items[i]);
      av_push(&groups, group);
    }
    IntLists hulls = {0};
    av_plane_mark_all(plane, points->items, points->len, "idle");
    for (int g = 0; g < groups.len; g++) {
      const AvInts *group = &groups.items[g];
      for (int k = 0; k < group->len; k++) av_plane_group(plane, group->items[k], g);
      const AvInts hull = graham_scan(plane, group);
      av_plane_path(plane, av_format("group %d", g), positions(plane, &hull), hull.len, true, NULL);
      AvInts inside = {0};
      for (int k = 0; k < group->len; k++)
        if (!av_ints_contains(&hull, group->items[k])) av_push(&inside, group->items[k]);
      if (inside.len > 0) av_plane_mark_all(plane, inside.items, inside.len, "rejected");
      av_push(&hulls, hull);
    }

    // Wrap: at most m steps, each taking the best of one tangent per small hull.
    AvInts wrap = {0};
    av_push(&wrap, start);
    av_plane_mark(plane, start, "path");
    av_plane_path(plane, "wrap", ((double[]){av_plane_x(plane, start), av_plane_y(plane, start)}), 1, false, "active");
    for (long long step = 0; step < m; step++) {
      const int here = av_last(&wrap);
      AvInts candidates = {0};
      for (int h = 0; h < hulls.len; h++) {
        const int q = tangent(plane, &hulls.items[h], here);
        av_push(&candidates, q);
      }
      AvInts others = {0};
      for (int k = 0; k < candidates.len; k++)
        if (!av_ints_contains(&wrap, candidates.items[k])) av_push(&others, candidates.items[k]);
      if (others.len > 0) av_plane_mark_all(plane, others.items, others.len, "frontier");
      int best = candidates.items[0];
      for (int k = 1; k < candidates.len; k++) {
        if (better(plane, here, candidates.items[k], best)) best = candidates.items[k];
      }
      if (others.len > 0) av_plane_mark_all(plane, others.items, others.len, "idle");
      if (best == start) {
        for (int g = 0; g < groups.len; g++) av_plane_path(plane, av_format("group %d", g), NULL, 0, false, NULL);
        av_plane_path(plane, "wrap", NULL, 0, false, NULL);
        av_plane_path(plane, "hull", positions(plane, &wrap), wrap.len, true, "done");
        av_set(t, "corners", av_int(wrap.len));
        return wrap;
      }
      av_push(&wrap, best);
      av_plane_mark(plane, best, "path");
      av_plane_extend(plane, "wrap", av_plane_x(plane, best), av_plane_y(plane, best));
    }

    av_notef(t, "%lld steps and the wrap is still open: the hull has more than %lld corners", m, m);
    for (int g = 0; g < groups.len; g++) av_plane_path(plane, av_format("group %d", g), NULL, 0, false, NULL);
    m = m * m;
    attempt++;
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "rejected", "Inside its group's hull");
  av_legend(t, "frontier", "Tangent from a group");
  av_legend(t, "path", "Corner found");
  av_legend(t, "active", "Wrap so far");
  av_legend(t, "done", "Convex hull");
  AvPlane *plane = av_plane(t, "plane", av_get(input, "plane"));
  AvInts points = {0};
  const AvJson *list = av_get(input, "points");
  for (int i = 0; i < av_len(list); i++) {
    const AvJson *point = av_at(list, i);
    const int added = av_plane_add_labelled(plane, av_at_real(point, 0), av_at_real(point, 1), name(i), "dot");
    av_push(&points, added);
  }
  chans_algorithm(plane, t, &points);
}

ALGOVIZ_TOPIC("geometry/chans-algorithm", run);

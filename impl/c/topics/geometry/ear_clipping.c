// Ear clipping: triangulate a simple polygon by cutting off one ear at a time.
#include <stdbool.h>

#include "algoviz/topic.h"

typedef struct {
  int v[3];
} Triangle;
typedef AV_VEC(Triangle) Triangles;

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

// The shoelace formula: positive when the corners run counter-clockwise.
static double twice_area(const AvPlane *plane, const AvInts *corners) {
  double total = 0.0;
  for (int i = 0; i < corners->len; i++) {
    const int a = corners->items[i];
    const int b = corners->items[(i + 1) % corners->len];
    total += av_plane_x(plane, a) * av_plane_y(plane, b) - av_plane_x(plane, b) * av_plane_y(plane, a);
  }
  return total;
}

// Is p inside the counter-clockwise triangle a, b, c, or on its boundary?
static bool in_triangle(const AvPlane *plane, int a, int b, int c, int p) {
  return cross(plane, a, b, p) >= 0 && cross(plane, b, c, p) >= 0 && cross(plane, c, a, p) >= 0;
}

// Where the n points are, for drawing a line through them: x0, y0, x1, y1, ...
static double *corners(const AvPlane *plane, const int *points, int n) {
  double *positions = AV_NEW(double, 2 * n + 1);
  for (int k = 0; k < n; k++) {
    positions[2 * k] = av_plane_x(plane, points[k]);
    positions[2 * k + 1] = av_plane_y(plane, points[k]);
  }
  return positions;
}

// Can the corner polygon[k] be cut off, along the diagonal between its two neighbours?
static bool is_ear(AvPlane *plane, AvTracer *t, const AvInts *polygon, int k) {
  const int m = polygon->len;
  const int a = polygon->items[(k + m - 1) % m];
  const int b = polygon->items[k];
  const int c = polygon->items[(k + 1) % m];
  av_plane_path(plane, "candidate", corners(plane, ((const int[]){a, b, c}), 3), 3, true, "active");
  // The polygon must turn left at b, or the triangle lies outside it.
  if (cross(plane, a, b, c) <= 0) {
    av_set(t, "test", av_str(av_format("%s is a reflex corner", name(b))));
    return false;
  }
  // No other corner may lie in the triangle. Only a reflex corner can, so only those are tested.
  for (int i = 0; i < m; i++) {
    const int v = polygon->items[i];
    if (v == a || v == b || v == c) continue;
    const int before = polygon->items[(i + m - 1) % m];
    const int after = polygon->items[(i + 1) % m];
    if (cross(plane, before, v, after) > 0) continue;  // convex
    av_plane_pair(plane, b, v);
    if (in_triangle(plane, a, b, c, v)) {
      av_set(t, "test", av_str(av_format("%s is inside", name(v))));
      return false;
    }
  }
  av_set(t, "test", av_str(av_format("%s is an ear", name(b))));
  return true;
}

// Return n - 2 triangles that cover the simple polygon with corners 0 .. n-1, in order.
static Triangles ear_clipping(AvPlane *plane, AvTracer *t, int n) {
  AvInts polygon = {0};
  for (int i = 0; i < n; i++) av_push(&polygon, i);
  if (twice_area(plane, &polygon) < 0) {
    for (int i = 0, j = polygon.len - 1; i < j; i++, j--) {
      const int swap = polygon.items[i];
      polygon.items[i] = polygon.items[j];
      polygon.items[j] = swap;
    }
    av_note(t, "The corners run clockwise: walk them the other way, so that the inside is on the left");
  }
  Triangles triangles = {0};
  int k = 0;
  int misses = 0;  // corners tested since the last ear; a simple polygon always has an ear
  while (polygon.len > 3 && misses < polygon.len) {
    const int m = polygon.len;
    av_plane_mark(plane, polygon.items[k], "active");
    if (is_ear(plane, t, &polygon, k)) {
      const int a = polygon.items[(k + m - 1) % m];
      const int b = polygon.items[k];
      const int c = polygon.items[(k + 1) % m];
      av_push(&triangles, (Triangle){{a, b, c}});
      av_plane_path(plane, av_format("triangle %s%s%s", name(a), name(b), name(c)),
                    corners(plane, ((const int[]){a, b, c}), 3), 3, true, "done");
      av_plane_mark(plane, b, "done");
      av_remove(&polygon, k);
      av_plane_path(plane, "polygon", corners(plane, polygon.items, polygon.len), polygon.len, true, NULL);
      av_set(t, "triangles", av_int(triangles.len));
      k = k % polygon.len;  // go on with the corner after the ear
      misses = 0;
    } else {
      av_plane_mark(plane, polygon.items[k], "idle");
      k = (k + 1) % m;
      misses++;
    }
  }
  av_plane_path(plane, "candidate", NULL, 0, false, NULL);
  if (polygon.len == 3) {
    const int a = polygon.items[0];
    const int b = polygon.items[1];
    const int c = polygon.items[2];
    av_push(&triangles, (Triangle){{a, b, c}});
    av_plane_path(plane, av_format("triangle %s%s%s", name(a), name(b), name(c)),
                  corners(plane, polygon.items, polygon.len), polygon.len, true, "done");
    av_set(t, "triangles", av_int(triangles.len));
  }
  return triangles;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Clipped");
  AvPlane *plane = av_plane(t, "plane", av_get(input, "plane"));
  AvInts all = {0};
  const AvJson *list = av_get(input, "polygon");
  for (int k = 0; k < av_len(list); k++) {
    const AvJson *corner = av_at(list, k);
    const char *label = name(all.len);
    const int added = av_plane_add_labelled(plane, av_at_real(corner, 0), av_at_real(corner, 1), label, "dot");
    av_push(&all, added);
  }
  const int n = all.len;
  av_plane_path(plane, "polygon", corners(plane, all.items, all.len), all.len, true, NULL);
  ear_clipping(plane, t, n);
  av_plane_path(plane, "polygon", corners(plane, all.items, all.len), all.len, true, NULL);
}

ALGOVIZ_TOPIC("geometry/ear-clipping", run);

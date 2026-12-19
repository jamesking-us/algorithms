// Half-plane intersection: the region on the left of every one of n directed lines, in O(n log n).
//
// Sort the lines by direction. Then go through them in that order, keeping a deque of the lines
// that still bound the region. A new line can make the corner at either end of the deque
// infeasible: pop that end, and repeat. Finally trim the ends against each other. The corners
// between neighbouring lines in the deque are the corners of the region.
#include <math.h>
#include <stdbool.h>

#include "algoviz/topic.h"

static const double EPS = 1e-9;  // how far outside a half-plane a point must be to count as outside it

typedef struct {
  double x;
  double y;
} Point;
typedef AV_VEC(Point) Points;

// The points to the left of the directed line through (px, py) with direction (dx, dy).
typedef struct {
  const char *name;
  double px, py, dx, dy;
} HalfPlane;
typedef AV_VEC(HalfPlane) HalfPlanes;

// Is (x, y) strictly to the right of the line?
static bool outside(const HalfPlane *h, Point p) { return h->dx * (p.y - h->py) - h->dy * (p.x - h->px) < -EPS; }

// Does the direction point into the upper half (angles from 0 up to, not including, 180 degrees)?
static bool upper(const HalfPlane *h) { return h->dy > 0 || (h->dy == 0 && h->dx > 0); }

// Order by the angle of the direction, counter-clockwise from the positive x axis, without computing it.
static int by_direction(const HalfPlane *a, const HalfPlane *b) {
  if (upper(a) != upper(b)) return upper(a) ? -1 : 1;
  const double turn = a->dx * b->dy - a->dy * b->dx;
  if (turn != 0) return turn > 0 ? -1 : 1;
  return 0;
}

// A line with its place in the input, for sorting: by direction, then by place.
typedef struct {
  HalfPlane h;
  int i;
} Numbered;

static int compare_numbered(const void *first, const void *second) {
  const Numbered *a = first;
  const Numbered *b = second;
  const int c = by_direction(&a->h, &b->h);
  return c != 0 ? c : (a->i > b->i) - (a->i < b->i);
}

// Where the two lines cross. They must not be parallel.
static Point meet(const HalfPlane *a, const HalfPlane *b) {
  const double t = ((b->px - a->px) * b->dy - (b->py - a->py) * b->dx) / (a->dx * b->dy - a->dy * b->dx);
  return (Point){a->px + t * a->dx, a->py + t * a->dy};
}

static bool parallel(const HalfPlane *a, const HalfPlane *b) { return a->dx * b->dy - a->dy * b->dx == 0; }

// Two points far along the line either way, so that the drawing, clipped to the plane, crosses it.
static double *line_ends(const AvPlane *plane, const HalfPlane *h) {
  const double span = av_plane_x_max(plane) - av_plane_x_min(plane) + av_plane_y_max(plane) - av_plane_y_min(plane);
  const double reach = span / fmax(fabs(h->dx), fabs(h->dy));
  double *ends = AV_NEW(double, 4);
  ends[0] = h->px - reach * h->dx;
  ends[1] = h->py - reach * h->dy;
  ends[2] = h->px + reach * h->dx;
  ends[3] = h->py + reach * h->dy;
  return ends;
}

// Draw the corners between neighbouring lines in the deque: the boundary of the region so far.
static void show_chain(AvPlane *plane, const HalfPlanes *deque, bool closed) {
  AvReals corners = {0};
  for (int k = 0; k + 1 < deque->len; k++) {
    const Point p = meet(&deque->items[k], &deque->items[k + 1]);
    av_push(&corners, p.x);
    av_push(&corners, p.y);
  }
  if (closed) {
    const Point p = meet(&av_last(deque), &deque->items[0]);
    av_push(&corners, p.x);
    av_push(&corners, p.y);
  }
  av_plane_path(plane, "region", corners.items, corners.len / 2, closed, closed ? "done" : "active");
}

// The area of a polygon whose corners run counter-clockwise (the shoelace formula).
static double area(const Points *corners) {
  double twice = 0.0;
  for (int k = 0; k < corners->len; k++) {
    const Point a = corners->items[k];
    const Point b = corners->items[(k + 1) % corners->len];
    twice += a.x * b.y - b.x * a.y;
  }
  return twice / 2.0;
}

// Report the corners and the area of the region.
static Points finish(AvPlane *plane, AvTracer *t, Points corners) {
  if (corners.len == 0) av_plane_path(plane, "region", NULL, 0, false, NULL);
  av_set(t, "corners", av_int(corners.len));
  av_set(t, "area", av_real(area(&corners)));
  return corners;
}

// A line no longer bounds the region: grey it out.
static void drop(AvPlane *plane, const HalfPlane *h) {
  av_plane_path(plane, h->name, line_ends(plane, h), 2, false, "rejected");
}

// Return the corners of the region inside every half-plane, counter-clockwise; empty if there is none.
static Points intersect(AvPlane *plane, AvText *text, AvTracer *t, const HalfPlanes *lines) {
  const Points none = {0};
  Numbered *order = AV_NEW(Numbered, lines->len + 1);
  for (int i = 0; i < lines->len; i++) order[i] = (Numbered){lines->items[i], i};
  av_sort(order, lines->len, sizeof order[0], compare_numbered);
  HalfPlanes deque = {0};
  for (int n = 0; n < lines->len; n++) {
    const HalfPlane h = order[n].h;
    av_plane_path(plane, h.name, line_ends(plane, &h), 2, false, "pivot");
    // A corner at either end of the deque that lies outside the new half-plane is cut off.
    while (deque.len >= 2 && outside(&h, meet(&deque.items[deque.len - 1], &deque.items[deque.len - 2]))) {
      const HalfPlane last = av_pop(&deque);
      drop(plane, &last);
      av_text_remove(text, deque.len, 1);
      show_chain(plane, &deque, false);
    }
    while (deque.len >= 2 && outside(&h, meet(&deque.items[0], &deque.items[1]))) {
      const HalfPlane first = deque.items[0];
      av_remove(&deque, 0);
      drop(plane, &first);
      av_text_remove(text, 0, 1);
      show_chain(plane, &deque, false);
    }
    if (deque.len > 0 && parallel(&h, &av_last(&deque))) {
      if (h.dx * av_last(&deque).dx + h.dy * av_last(&deque).dy < 0) {
        av_notef(t, "%s faces %s with nothing between them: the region is empty", h.name, av_last(&deque).name);
        return finish(plane, t, none);
      }
      if (!outside(&h, (Point){av_last(&deque).px, av_last(&deque).py})) {
        drop(plane, &h);  // the same direction, but further out: it adds nothing
        continue;
      }
      const HalfPlane last = av_pop(&deque);  // the same direction, further in: it replaces the last line
      drop(plane, &last);
      av_text_remove(text, deque.len, 1);
    }
    av_push(&deque, h);
    av_text_append(text, h.name);
    av_plane_path(plane, h.name, line_ends(plane, &h), 2, false, "active");
    show_chain(plane, &deque, false);
  }

  // The two ends can still cut each other off.
  while (deque.len >= 3 && outside(&deque.items[0], meet(&deque.items[deque.len - 1], &deque.items[deque.len - 2]))) {
    const HalfPlane last = av_pop(&deque);
    drop(plane, &last);
    av_text_remove(text, deque.len, 1);
    show_chain(plane, &deque, false);
  }
  while (deque.len >= 3 && outside(&av_last(&deque), meet(&deque.items[0], &deque.items[1]))) {
    const HalfPlane first = deque.items[0];
    av_remove(&deque, 0);
    drop(plane, &first);
    av_text_remove(text, 0, 1);
    show_chain(plane, &deque, false);
  }
  if (deque.len < 3 || parallel(&av_last(&deque), &deque.items[0])) {
    av_note(t, "Too few lines are left to close a region: it is empty");
    return finish(plane, t, none);
  }
  Points corners = {0};
  for (int k = 0; k < deque.len; k++) {
    const Point p = meet(&deque.items[k], &deque.items[(k + 1) % deque.len]);
    av_push(&corners, p);
  }
  if (area(&corners) <= EPS) {
    // The sweep assumes the answer has some area; when the lines only touch, what is left is a sliver of nothing.
    av_note(t, "The lines leave at most a point or a segment: no region");
    return finish(plane, t, none);
  }
  show_chain(plane, &deque, true);
  return finish(plane, t, corners);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "pivot", "Line being added");
  av_legend(t, "active", "Line in the deque");
  av_legend(t, "rejected", "Line dropped");
  av_legend(t, "done", "Region");
  AvPlane *plane = av_plane(t, "plane", av_get(input, "plane"));
  HalfPlanes lines = {0};
  const AvJson *list = av_get(input, "lines");
  for (int k = 0; k < av_len(list); k++) {
    const AvJson *line = av_at(list, k);
    const double x0 = av_at_real(line, 0);
    const double y0 = av_at_real(line, 1);
    const double x1 = av_at_real(line, 2);
    const double y1 = av_at_real(line, 3);
    const HalfPlane h = {av_format("%c", (char)('A' + k)), x0, y0, x1 - x0, y1 - y0};
    av_plane_path(plane, h.name, line_ends(plane, &h), 2, false, NULL);
    av_plane_add_labelled(plane, (x0 + x1) / 2.0, (y0 + y1) / 2.0, h.name, "dot");
    av_push(&lines, h);
  }
  // The four sides of the plane, counter-clockwise, keep the region bounded.
  const double x_min = av_plane_x_min(plane);
  const double x_max = av_plane_x_max(plane);
  const double y_min = av_plane_y_min(plane);
  const double y_max = av_plane_y_max(plane);
  av_push(&lines, (HalfPlane){"s", x_min, y_min, 1.0, 0.0});
  av_push(&lines, (HalfPlane){"e", x_max, y_min, 0.0, 1.0});
  av_push(&lines, (HalfPlane){"n", x_max, y_max, -1.0, 0.0});
  av_push(&lines, (HalfPlane){"w", x_min, y_max, 0.0, -1.0});
  AvText *text = av_text(t, "deque", "");
  intersect(plane, text, t, &lines);
}

ALGOVIZ_TOPIC("geometry/half-plane-intersection", run);

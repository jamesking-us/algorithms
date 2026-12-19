// Bentley-Ottmann: every crossing among line segments, found by sweeping a vertical line from left to right.
//
// Everything is exact. Endpoints are whole numbers, and a crossing's x is kept as a fraction
// num / den, so events are ordered by cross-multiplying integers. Floating point is used only
// to tell the plane where to draw.
#include <stdbool.h>
#include <stdint.h>

#include "algoviz/topic.h"

typedef enum { KIND_LEFT, KIND_CROSSING, KIND_RIGHT } Kind;

// x1, y1, x2, y2 with x1 < x2
typedef struct {
  int64_t v[4];
} Segment;

// Segment names: A, B, ..., Z, then A1, B1, ...
static const char *name(int i) {
  char letter = (char)('A' + i % 26);
  return i < 26 ? av_format("%c", letter) : av_format("%c%d", letter, i / 26);
}

// Positive when a -> b -> c turns left, negative when it turns right.
static int64_t orient(int64_t ax, int64_t ay, int64_t bx, int64_t by, int64_t cx, int64_t cy) {
  return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
}

// Something happens where the sweep line reaches x = num / den (den > 0).
typedef struct {
  int64_t num;
  int64_t den;
  Kind kind;
  int a;      // the segment; for a crossing, the one that is lower just before it
  int b;      // for a crossing, the one that is higher just before it
  int point;  // the point in the plane that marks it
} Event;

typedef struct {
  int a;
  int b;
} Crossing;

// Segments in general position: none vertical, no shared endpoints, no endpoint on another
// segment, no three through one point, and no two events at the same x.
typedef struct {
  AvTracer *t;
  AvPlane *plane;
  const Segment *seg;
  int count;
  AvInts status;              // the segments the sweep line cuts, from bottom to top
  AV_VEC(Event) events;       // in increasing x: the sweep takes the first
  bool *known;                // crossings already scheduled, count x count
  int tested;
  AV_VEC(Crossing) crossings;
} Sweep;

static void draw(Sweep *sweep, int s, const char *state) {
  const Segment g = sweep->seg[s];
  av_plane_path(sweep->plane, name(s), ((double[]){(double)g.v[0], (double)g.v[1], (double)g.v[2], (double)g.v[3]}), 2,
                false, state);
}

// Is segment s below segment u where the sweep line is, at x = num / den?
static bool lower(const Sweep *sweep, int s, int u, int64_t num, int64_t den) {
  // On segment s, y = y1 + (x - x1) * dy / dx = (y1 * dx * den + (num - x1 * den) * dy) / (dx * den).
  const int64_t sx1 = sweep->seg[s].v[0], sy1 = sweep->seg[s].v[1], sx2 = sweep->seg[s].v[2], sy2 = sweep->seg[s].v[3];
  const int64_t s_num = sy1 * (sx2 - sx1) * den + (num - sx1 * den) * (sy2 - sy1);
  const int64_t s_den = (sx2 - sx1) * den;
  const int64_t ux1 = sweep->seg[u].v[0], uy1 = sweep->seg[u].v[1], ux2 = sweep->seg[u].v[2], uy2 = sweep->seg[u].v[3];
  const int64_t u_num = uy1 * (ux2 - ux1) * den + (num - ux1 * den) * (uy2 - uy1);
  const int64_t u_den = (ux2 - ux1) * den;
  return s_num * u_den < u_num * s_den;
}

// Put an event into the queue, keeping it ordered by x.
static void schedule(Sweep *sweep, Event event) {
  int i = sweep->events.len;
  while (i > 0 && event.num * sweep->events.items[i - 1].den < sweep->events.items[i - 1].num * event.den) i--;
  av_insert(&sweep->events, i, event);
}

static void show_status(Sweep *sweep) {
  const char *text = "";
  for (int k = 0; k < sweep->status.len; k++) {
    text = av_format("%s%s%s", text, k == 0 ? "" : ", ", name(sweep->status.items[k]));
  }
  av_set(sweep->t, "status", av_str(sweep->status.len == 0 ? "empty" : text));
}

// Segments s (below) and u (above) have just become neighbours. Do they cross ahead of the sweep?
static void test(Sweep *sweep, int s, int u, const Event *now) {
  sweep->tested++;
  av_set(sweep->t, "pairs tested", av_int(sweep->tested));
  draw(sweep, s, "frontier");
  draw(sweep, u, "frontier");
  const int64_t ax = sweep->seg[s].v[0], ay = sweep->seg[s].v[1], bx = sweep->seg[s].v[2], by = sweep->seg[s].v[3];
  const int64_t cx = sweep->seg[u].v[0], cy = sweep->seg[u].v[1], dx = sweep->seg[u].v[2], dy = sweep->seg[u].v[3];
  // They cross when each segment's ends lie on opposite sides of the other one.
  const bool crossing = ((orient(ax, ay, bx, by, cx, cy) > 0) != (orient(ax, ay, bx, by, dx, dy) > 0)) &&
                        ((orient(cx, cy, dx, dy, ax, ay) > 0) != (orient(cx, cy, dx, dy, bx, by) > 0));
  bool *row = &sweep->known[s * sweep->count];
  if (crossing && !row[u]) {
    // The crossing is at (ax, ay) + t (bx - ax, by - ay) with t = cross(c - a, d - c) / cross(b - a, d - c).
    int64_t den = (bx - ax) * (dy - cy) - (by - ay) * (dx - cx);
    const int64_t t_num = (cx - ax) * (dy - cy) - (cy - ay) * (dx - cx);
    int64_t x_num = ax * den + (bx - ax) * t_num;
    int64_t y_num = ay * den + (by - ay) * t_num;
    if (den < 0) {
      den = -den;
      x_num = -x_num;
      y_num = -y_num;
    }
    // Only a crossing to the right of the sweep line is news: those to the left are done.
    if (x_num * now->den > now->num * den) {
      row[u] = true;
      sweep->known[u * sweep->count + s] = true;
      const int point = av_plane_add_labelled(sweep->plane, (double)x_num / (double)den, (double)y_num / (double)den,
                                              NULL, "diamond");
      av_plane_mark(sweep->plane, point, "frontier");
      schedule(sweep, (Event){x_num, den, KIND_CROSSING, s, u, point});
    }
  }
  draw(sweep, s, "active");
  draw(sweep, u, "active");
}

// A segment starts: put it in its place in the status and test it against its two new neighbours.
static void arrive(Sweep *sweep, const Event *event) {
  const int s = event->a;
  av_plane_mark(sweep->plane, event->point, "visited");
  int i = 0;
  while (i < sweep->status.len && lower(sweep, sweep->status.items[i], s, event->num, event->den)) i++;
  av_insert(&sweep->status, i, s);
  draw(sweep, s, "active");
  show_status(sweep);
  if (i > 0) test(sweep, sweep->status.items[i - 1], s, event);
  if (i + 1 < sweep->status.len) test(sweep, s, sweep->status.items[i + 1], event);
}

// A segment ends: its two neighbours become neighbours of each other, so test them.
static void leave(Sweep *sweep, const Event *event) {
  const int s = event->a;
  av_plane_mark(sweep->plane, event->point, "visited");
  const int i = av_ints_index(&sweep->status, s);
  av_remove(&sweep->status, i);
  draw(sweep, s, "done");
  show_status(sweep);
  if (0 < i && i < sweep->status.len) test(sweep, sweep->status.items[i - 1], sweep->status.items[i], event);
}

// Two neighbours cross: report it, swap them, and test each against its new neighbour.
static void cross(Sweep *sweep, const Event *event) {
  const int a = event->a;
  const int b = event->b;
  av_plane_mark(sweep->plane, event->point, "path");
  av_push(&sweep->crossings, (Crossing){a, b});
  av_set(sweep->t, "crossings", av_int(sweep->crossings.len));
  const int i = av_ints_index(&sweep->status, a);
  sweep->status.items[i] = b;
  sweep->status.items[i + 1] = a;
  show_status(sweep);
  if (i > 0) test(sweep, sweep->status.items[i - 1], b, event);
  if (i + 2 < sweep->status.len) test(sweep, a, sweep->status.items[i + 2], event);
}

static void sweep_run(Sweep *sweep, const int *left_points, const int *right_points) {
  for (int k = 0; k < sweep->count; k++) {
    schedule(sweep, (Event){sweep->seg[k].v[0], 1, KIND_LEFT, k, -1, left_points[k]});
    schedule(sweep, (Event){sweep->seg[k].v[2], 1, KIND_RIGHT, k, -1, right_points[k]});
  }
  while (sweep->events.len > 0) {
    const Event event = sweep->events.items[0];
    av_remove(&sweep->events, 0);
    const double x = (double)event.num / (double)event.den;
    av_plane_path(sweep->plane, "sweep",
                  ((double[]){x, av_plane_y_min(sweep->plane), x, av_plane_y_max(sweep->plane)}), 2, false, "pivot");
    if (event.kind == KIND_LEFT) {
      arrive(sweep, &event);
    } else if (event.kind == KIND_RIGHT) {
      leave(sweep, &event);
    } else {
      cross(sweep, &event);
    }
  }
  av_plane_path(sweep->plane, "sweep", NULL, 0, false, NULL);
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "plane", av_get(input, "plane"));
  const AvJson *list = av_get(input, "segments");
  const int count = av_len(list);
  Segment *segments = AV_NEW(Segment, count);
  for (int k = 0; k < count; k++) {
    const AvJson *g = av_at(list, k);
    const Segment s = {{av_at_int(g, 0), av_at_int(g, 1), av_at_int(g, 2), av_at_int(g, 3)}};
    segments[k] = s.v[0] < s.v[2] ? s : (Segment){{s.v[2], s.v[3], s.v[0], s.v[1]}};
  }
  int *left_points = AV_NEW(int, count);
  int *right_points = AV_NEW(int, count);
  for (int s = 0; s < count; s++) {
    left_points[s] = av_plane_add_labelled(plane, (double)segments[s].v[0], (double)segments[s].v[1], name(s), "dot");
    right_points[s] = av_plane_add(plane, (double)segments[s].v[2], (double)segments[s].v[3]);
  }
  Sweep sweep = {t, plane, segments, count, {0}, {0}, AV_NEW(bool, count * count), 0, {0}};
  for (int s = 0; s < count; s++) draw(&sweep, s, NULL);
  av_set(t, "brute force", av_int(count * (count - 1) / 2));
  av_set(t, "pairs tested", av_int(0));
  av_set(t, "crossings", av_int(0));
  sweep_run(&sweep, left_points, right_points);
}

ALGOVIZ_TOPIC("geometry/sweep-line-intersections", run);

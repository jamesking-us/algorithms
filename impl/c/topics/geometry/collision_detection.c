// Collision detection between two convex polygons: a quick test on their bounding boxes, then the separating
// axis theorem (SAT) and the Gilbert-Johnson-Keerthi algorithm (GJK).
//
// Two convex shapes are apart exactly when some line separates them, and then one such line is parallel to an
// edge of one of them. SAT projects both polygons onto the normal of every edge: a gap on any axis proves they
// are apart, and if every axis overlaps, the smallest overlap gives the shortest push that separates them.
// GJK asks the same question of the Minkowski difference A - B, the set of all a - b: the shapes meet exactly
// when it contains the origin. It builds a triangle of points of A - B, each found by a support query (the
// point furthest in a direction), always heading towards the origin, until the triangle holds the origin or
// a support point fails to get past it.
#include <math.h>

#include "algoviz/topic.h"

typedef struct {
  double x, y;
} Point;

typedef AV_VEC(Point) Polygon;

enum { MAX_STEPS = 32 };  // GJK never needs this many steps on the shapes here; it only guards against looping

// Newton's method from above: each step lands nearer the root, until it stops getting smaller.
static double square_root(double x) {
  if (x <= 0.0) return 0.0;
  double r = x > 1.0 ? x : 1.0;
  while (true) {
    const double next = 0.5 * (r + x / r);
    if (next >= r) return r;
    r = next;
  }
}

static double dot(Point a, Point b) { return a.x * b.x + a.y * b.y; }

static double cross(Point a, Point b) { return a.x * b.y - a.y * b.x; }

static double min2(double a, double b) { return b < a ? b : a; }
static double max2(double a, double b) { return a < b ? b : a; }

// The number to two decimal places, written the same way in every language.
static const char *decimal(double value) {
  const int hundredths = (int)(fabs(value) * 100.0 + 0.5);
  const char *text = av_format("%d.%d%d", hundredths / 100, hundredths % 100 / 10, hundredths % 10);
  return value < 0.0 && hundredths > 0 ? av_format("-%s", text) : text;
}

typedef struct {
  double x0, y0, x1, y1;
} Box;

// The axis-aligned bounding box: least x, least y, greatest x, greatest y.
static Box box_of(const Polygon *poly) {
  Box out = {poly->items[0].x, poly->items[0].y, poly->items[0].x, poly->items[0].y};
  for (int k = 0; k < poly->len; k++) {
    const Point p = poly->items[k];
    out.x0 = min2(out.x0, p.x);
    out.y0 = min2(out.y0, p.y);
    out.x1 = max2(out.x1, p.x);
    out.y1 = max2(out.y1, p.y);
  }
  return out;
}

// The interval the polygon covers along the axis, in units of the axis's length squared.
static void projection(const Polygon *poly, Point axis, double *lo_out, double *hi_out) {
  double lo = dot(poly->items[0], axis), hi = lo;
  for (int k = 1; k < poly->len; k++) {
    const double d = dot(poly->items[k], axis);
    lo = min2(lo, d);
    hi = max2(hi, d);
  }
  *lo_out = lo;
  *hi_out = hi;
}

// The polygon's points as x, y pairs for a path.
static double *xy_of(const Polygon *poly) {
  double *out = AV_NEW(double, 2 * poly->len + 2);
  for (int k = 0; k < poly->len; k++) {
    out[2 * k] = poly->items[k].x;
    out[2 * k + 1] = poly->items[k].y;
  }
  return out;
}

// Project both polygons onto every edge normal. Returns false on finding a gap, or else true with the shortest
// vector that pushes B out of A (zero length when they only touch).
static bool sat(const Polygon *a, const Polygon *b, AvPlane *shapes, AvGrid *axes, double reach, AvTracer *t,
                Point *push) {
  bool found = false;
  Point best = {0.0, 0.0};
  int best_row = -1;
  double least = 0.0;  // the shortest push found so far
  const char *owners[2] = {"A", "B"};
  const Polygon *polygons[2] = {a, b};
  for (int o = 0; o < 2; o++) {
    const Polygon *poly = polygons[o];
    for (int i = 0; i < poly->len; i++) {
      const Point p = poly->items[i];
      const Point q = poly->items[(i + 1) % poly->len];
      const Point axis = {q.y - p.y, p.x - q.x};  // the outward normal of edge p -> q
      const double length2 = dot(axis, axis);
      const double unit = square_root(length2);
      double a_lo, a_hi, b_lo, b_hi;
      projection(a, axis, &a_lo, &a_hi);
      projection(b, axis, &b_lo, &b_hi);
      const char *name = av_format("%s%d", owners[o], i + 1);
      // Distances along the axis are the projections divided by the axis's length.
      const int row = av_grid_add_row(axes, name);
      av_grid_set_real(axes, row, 0, a_lo / unit);
      av_grid_set_real(axes, row, 1, a_hi / unit);
      av_grid_set_real(axes, row, 2, b_lo / unit);
      av_grid_set_real(axes, row, 3, b_hi / unit);
      // The axis through the origin, across the plane, with each projection drawn along it.
      const double stretch = reach / unit;
      av_plane_path(shapes, "axis", ((double[]){-axis.x * stretch, -axis.y * stretch, axis.x * stretch, axis.y * stretch}),
                    2, false, NULL);
      av_plane_path(shapes, "A on axis",
                    ((double[]){axis.x * a_lo / length2, axis.y * a_lo / length2, axis.x * a_hi / length2,
                                axis.y * a_hi / length2}),
                    2, false, "frontier");
      av_plane_path(shapes, "B on axis",
                    ((double[]){axis.x * b_lo / length2, axis.y * b_lo / length2, axis.x * b_hi / length2,
                                axis.y * b_hi / length2}),
                    2, false, "tree");
      // B can leave by moving along the axis either way; the shorter way is the overlap.
      const double forward = a_hi - b_lo, backward = b_hi - a_lo;
      const double overlap = min2(forward, backward);
      if (overlap < 0.0) {
        av_grid_set_text(axes, row, 4, "gap");
        av_grid_mark(axes, row, 4, "rejected");
        av_notef(t, "Axis %s shows a gap: a line along edge %s separates the shapes", name, name);
        return false;
      }
      const double depth = overlap / unit;
      av_grid_set_real(axes, row, 4, depth);
      if (!found || depth < least) {
        if (best_row >= 0) av_grid_mark(axes, best_row, 4, "idle");
        least = depth;
        best_row = row;
        av_grid_mark(axes, row, 4, "path");
        const double sign = forward <= backward ? 1.0 : -1.0;
        best = (Point){sign * axis.x * overlap / length2, sign * axis.y * overlap / length2};
        found = true;
      }
    }
  }
  av_plane_path(shapes, "axis", NULL, 0, false, NULL);
  av_plane_path(shapes, "A on axis", NULL, 0, false, NULL);
  av_plane_path(shapes, "B on axis", NULL, 0, false, NULL);
  *push = best;
  return found;
}

// The vertex furthest in direction d; ties go to the earlier vertex.
static Point support(const Polygon *poly, Point d) {
  Point best = poly->items[0];
  for (int k = 1; k < poly->len; k++)
    if (dot(poly->items[k], d) > dot(best, d)) best = poly->items[k];
  return best;
}

static const char *whole(double x) { return x >= 0.0 ? av_format("%d", (int)x) : av_format("-%d", (int)(-x)); }

static const char *point_text(Point p) { return av_format("(%s, %s)", whole(p.x), whole(p.y)); }

static Point minkowski(const Polygon *a, const Polygon *b, Point d) {
  const Point p = support(a, d), q = support(b, (Point){-d.x, -d.y});
  return (Point){p.x - q.x, p.y - q.y};
}

typedef enum { NO_ANSWER, MEET, APART } Answer;

// Whether the closed polygons meet: does A - B contain the origin? NO_ANSWER if it gives up after MAX_STEPS.
static Answer gjk(const Polygon *a, const Polygon *b, AvPlane *diff, AvTracer *t) {
  Point d = {1.0, 0.0};
  Polygon simplex = {0};
  av_push(&simplex, minkowski(a, b, d));
  av_plane_path(diff, "simplex", xy_of(&simplex), simplex.len, false, "active");
  if (simplex.items[0].x == 0.0 && simplex.items[0].y == 0.0) return MEET;
  d = (Point){-simplex.items[0].x, -simplex.items[0].y};
  for (int step = 0; step < MAX_STEPS; step++) {
    const Point last = av_last(&simplex);
    av_plane_path(diff, "direction", ((double[]){last.x, last.y, last.x + d.x * 0.5, last.y + d.y * 0.5}), 2, false,
                  "frontier");
    const Point p = minkowski(a, b, d);
    av_set(t, "support", av_str(point_text(p)));
    if (dot(p, d) < 0.0) {
      av_plane_path(diff, "direction", NULL, 0, false, NULL);
      av_note(t, "The furthest point of A - B in that direction stops short of the origin: the shapes are apart");
      return APART;
    }
    av_push(&simplex, p);
    av_plane_path(diff, "simplex", xy_of(&simplex), simplex.len, simplex.len == 3, "active");
    if (simplex.len == 2) {
      const Point q = simplex.items[0], newest = simplex.items[1];
      const Point edge = {q.x - newest.x, q.y - newest.y};
      const Point to_origin = {-newest.x, -newest.y};
      const double turn = cross(edge, to_origin);
      if (turn == 0.0) {  // the origin is on the line through the two points, and between them
        av_plane_path(diff, "direction", NULL, 0, false, NULL);
        av_note(t, "The origin lies on the segment between the two points: A - B reaches it, so the shapes meet");
        return MEET;
      }
      d = turn > 0.0 ? (Point){-edge.y, edge.x} : (Point){edge.y, -edge.x};
    } else {
      const Point c = simplex.items[0], q = simplex.items[1], newest = simplex.items[2];
      const Point to_origin = {-newest.x, -newest.y};
      const Point ab = {q.x - newest.x, q.y - newest.y};
      const Point ac = {c.x - newest.x, c.y - newest.y};
      const Point ab_out = cross(ab, ac) < 0.0 ? (Point){-ab.y, ab.x} : (Point){ab.y, -ab.x};  // away from c
      const Point ac_out = cross(ac, ab) < 0.0 ? (Point){-ac.y, ac.x} : (Point){ac.y, -ac.x};  // away from q
      if (dot(ab_out, to_origin) > 0.0) {
        simplex.len = 0;
        av_push(&simplex, q);
        av_push(&simplex, newest);
        d = ab_out;
      } else if (dot(ac_out, to_origin) > 0.0) {
        simplex.len = 0;
        av_push(&simplex, c);
        av_push(&simplex, newest);
        d = ac_out;
      } else {
        av_plane_path(diff, "direction", NULL, 0, false, NULL);
        av_note(t, "The triangle holds the origin: A - B contains it, so the shapes meet");
        return MEET;
      }
      av_plane_path(diff, "simplex", xy_of(&simplex), simplex.len, false, "active");
    }
  }
  return NO_ANSWER;
}

static int by_point(const void *a, const void *b) {
  const Point *p = a;
  const Point *q = b;
  if (p->x != q->x) return p->x < q->x ? -1 : 1;
  if (p->y != q->y) return p->y < q->y ? -1 : 1;
  return 0;
}

static bool turns_left(const Polygon *chain, Point p) {
  const Point a = chain->items[chain->len - 2];
  const Point b = chain->items[chain->len - 1];
  return cross((Point){b.x - a.x, b.y - a.y}, (Point){p.x - a.x, p.y - a.y}) > 0.0;
}

// The convex hull, counterclockwise (Andrew's monotone chain).
static Polygon hull(const Polygon *given) {
  Polygon pts = {0};
  for (int k = 0; k < given->len; k++) av_push(&pts, given->items[k]);
  av_sort(pts.items, pts.len, sizeof(Point), by_point);
  int kept = 0;
  for (int k = 0; k < pts.len; k++) {
    if (kept > 0 && pts.items[kept - 1].x == pts.items[k].x && pts.items[kept - 1].y == pts.items[k].y) continue;
    pts.items[kept++] = pts.items[k];
  }
  pts.len = kept;
  if (pts.len < 3) return pts;
  Polygon lower = {0}, upper = {0};
  for (int k = 0; k < pts.len; k++) {
    while (lower.len >= 2 && !turns_left(&lower, pts.items[k])) lower.len--;
    av_push(&lower, pts.items[k]);
  }
  for (int k = pts.len - 1; k >= 0; k--) {
    while (upper.len >= 2 && !turns_left(&upper, pts.items[k])) upper.len--;
    av_push(&upper, pts.items[k]);
  }
  Polygon out = {0};
  for (int k = 0; k < lower.len - 1; k++) av_push(&out, lower.items[k]);
  for (int k = 0; k < upper.len - 1; k++) av_push(&out, upper.items[k]);
  return out;
}

// A square view around the points and the origin, with a margin.
static void bounds(const Polygon *points, double *lo_out, double *hi_out) {
  double lo = 0.0, hi = 0.0;
  for (int k = 0; k < points->len; k++) {
    const double x = points->items[k].x, y = points->items[k].y;
    double least = lo;
    if (x < least) least = x;
    if (y < least) least = y;
    lo = least;
    double most = hi;
    if (most < x) most = x;
    if (most < y) most = y;
    hi = most;
  }
  *lo_out = lo - 2.0;
  *hi_out = hi + 2.0;
}

static AvJson *square(double lo, double hi) {
  AvJson *spec = av_json_object();
  av_json_put(spec, "x_min", av_real(lo));
  av_json_put(spec, "x_max", av_real(hi));
  av_json_put(spec, "y_min", av_real(lo));
  av_json_put(spec, "y_max", av_real(hi));
  return spec;
}

static Polygon read_polygon(const AvJson *list) {
  Polygon out = {0};
  for (int k = 0; k < av_len(list); k++) {
    const AvJson *p = av_at(list, k);
    av_push(&out, (Point){av_at_real(p, 0), av_at_real(p, 1)});
  }
  return out;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "A");
  av_legend(t, "tree", "B");
  av_legend(t, "active", "Simplex");
  av_legend(t, "path", "Push-out");
  const Polygon a = read_polygon(av_get(input, "a")), b = read_polygon(av_get(input, "b"));
  Polygon both = {0};
  for (int k = 0; k < a.len; k++) av_push(&both, a.items[k]);
  for (int k = 0; k < b.len; k++) av_push(&both, b.items[k]);
  double lo, hi;
  bounds(&both, &lo, &hi);
  AvPlane *shapes = av_plane(t, "shapes", square(lo, hi));
  av_plane_filled_path(shapes, "A", xy_of(&a), a.len, "frontier");
  av_plane_filled_path(shapes, "B", xy_of(&b), b.len, "tree");

  // Broad phase: boxes are cheap to compare, and boxes that miss each other prove the shapes miss.
  const Box ba = box_of(&a), bb = box_of(&b);
  av_plane_path(shapes, "box A", ((double[]){ba.x0, ba.y0, ba.x1, ba.y0, ba.x1, ba.y1, ba.x0, ba.y1}), 4, true,
                "frontier");
  av_plane_path(shapes, "box B", ((double[]){bb.x0, bb.y0, bb.x1, bb.y0, bb.x1, bb.y1, bb.x0, bb.y1}), 4, true, "tree");
  if (ba.x1 < bb.x0 || bb.x1 < ba.x0 || ba.y1 < bb.y0 || bb.y1 < ba.y0) {
    av_note(t, "The bounding boxes do not overlap: the shapes cannot touch, and no closer test is needed");
    return;
  }
  av_note(t, "The bounding boxes overlap, so look closer");

  static const char *const no_rows[1] = {NULL};
  const char *columns[] = {"A from", "A to", "B from", "B to", "overlap"};
  AvGrid *axes = av_table(t, "axes", no_rows, 0, columns, 5);
  Point push;
  if (sat(&a, &b, shapes, axes, hi - lo, t, &push)) {
    const double length2 = dot(push, push);
    if (length2 == 0.0) {
      av_note(t, "Every axis overlaps, the least by nothing: the shapes touch");
    } else {
      Polygon moved = {0};
      for (int k = 0; k < b.len; k++) av_push(&moved, (Point){b.items[k].x + push.x, b.items[k].y + push.y});
      av_plane_path(shapes, "push-out", ((double[]){0.0, 0.0, push.x, push.y}), 2, false, "path");
      av_plane_path(shapes, "B pushed out", xy_of(&moved), moved.len, true, "path");
      av_notef(t, "Every axis overlaps: they collide. Pushing B by (%s, %s), %s long, separates them", decimal(push.x),
               decimal(push.y), decimal(square_root(length2)));
    }
  }

  Polygon all = {0};
  for (int i = 0; i < a.len; i++)
    for (int j = 0; j < b.len; j++) av_push(&all, (Point){a.items[i].x - b.items[j].x, a.items[i].y - b.items[j].y});
  const Polygon differences = hull(&all);
  double dlo, dhi;
  bounds(&differences, &dlo, &dhi);
  AvPlane *diff = av_plane(t, "A - B", square(dlo, dhi));
  av_plane_filled_path(diff, "A - B", xy_of(&differences), differences.len, "visited");
  const int origin = av_plane_add_labelled(diff, 0.0, 0.0, "origin", "diamond");
  av_plane_mark(diff, origin, "target");
  av_note(t, "GJK: does A - B contain the origin?");
  const Answer met = gjk(&a, &b, diff, t);
  av_set(t, "GJK", av_str(met == NO_ANSWER ? "no answer" : met == MEET ? "meet" : "apart"));
}

ALGOVIZ_TOPIC("geometry/collision-detection", run);

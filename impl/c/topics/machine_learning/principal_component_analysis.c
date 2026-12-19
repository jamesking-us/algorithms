// Principal component analysis: find the direction along which the data varies most, and measure every point along it.
#include <math.h>

#include "algoviz/topic.h"

// The covariance matrix [[xx, xy], [xy, yy]], as its three different entries.
typedef struct {
  double xx;
  double xy;
  double yy;
} Covariance;

typedef struct {
  double x;
  double y;
} Vector;

// Move the data so that its mean sits at the origin: PCA is about spread, not position.
static void centre(AvPlane *plane, const AvInts *points) {
  double sum_x = 0.0;
  double sum_y = 0.0;
  for (int k = 0; k < points->len; k++) {
    sum_x += av_plane_x(plane, points->items[k]);
    sum_y += av_plane_y(plane, points->items[k]);
  }
  const double mean_x = sum_x / (double)points->len;
  const double mean_y = sum_y / (double)points->len;
  const int mean = av_plane_add_labelled(plane, mean_x, mean_y, "mean", "diamond");
  for (int k = 0; k < points->len; k++) {
    const int p = points->items[k];
    av_plane_move(plane, p, av_plane_x(plane, p) - mean_x, av_plane_y(plane, p) - mean_y);
  }
  av_plane_move(plane, mean, 0.0, 0.0);
}

// The covariance matrix of centred data.
static Covariance covariance(const AvPlane *plane, const AvInts *points) {
  double xx = 0.0;
  double xy = 0.0;
  double yy = 0.0;
  for (int k = 0; k < points->len; k++) {
    const int p = points->items[k];
    xx += av_plane_x(plane, p) * av_plane_x(plane, p);
    xy += av_plane_x(plane, p) * av_plane_y(plane, p);
    yy += av_plane_y(plane, p) * av_plane_y(plane, p);
  }
  const double divisor = (double)((points->len > 2 ? points->len : 2) - 1);
  return (Covariance){xx / divisor, xy / divisor, yy / divisor};
}

// The variance of the data measured along the unit vector v: v · (C v).
static double variance_along(const Covariance *c, const Vector *v) {
  return v->x * (c->xx * v->x + c->xy * v->y) + v->y * (c->xy * v->x + c->yy * v->y);
}

// Two ends of the line through the origin along v, far enough apart to cross the whole plane, as x0, y0, x1, y1.
static const double *line_through_origin(const AvPlane *plane, const Vector *v) {
  const double reach = (av_plane_x_max(plane) - av_plane_x_min(plane)) + (av_plane_y_max(plane) - av_plane_y_min(plane));
  double *xy = AV_NEW(double, 4);
  xy[0] = -reach * v->x;
  xy[1] = -reach * v->y;
  xy[2] = reach * v->x;
  xy[3] = reach * v->y;
  return xy;
}

// Power iteration: multiply a vector by the matrix and rescale it to length 1, until it stops turning.
//
// Each multiplication stretches the vector most along the direction of greatest variance, so
// that direction takes over. Returns the unit vector it settles on.
static Vector first_component(AvPlane *plane, AvTracer *t, const Covariance *c, Vector start, int max_iterations,
                              double tolerance) {
  double length = sqrt(start.x * start.x + start.y * start.y);
  Vector v = {start.x / length, start.y / length};
  av_plane_path(plane, "direction", line_through_origin(plane, &v), 2, false, NULL);
  av_set(t, "variance along it", av_real(variance_along(c, &v)));
  for (int iteration = 1; iteration <= max_iterations; iteration++) {
    Vector w = {c->xx * v.x + c->xy * v.y, c->xy * v.x + c->yy * v.y};
    length = sqrt(w.x * w.x + w.y * w.y);
    if (length == 0.0) break;  // no variance in this direction at all: nothing to follow
    w.x /= length;
    w.y /= length;
    const double turned = (w.x - v.x) * (w.x - v.x) + (w.y - v.y) * (w.y - v.y);
    v = w;
    av_set(t, "iteration", av_int(iteration));
    av_plane_path(plane, "direction", line_through_origin(plane, &v), 2, false, NULL);
    av_set(t, "variance along it", av_real(variance_along(c, &v)));
    if (turned < tolerance * tolerance) break;
  }
  return v;
}

// Replace each point by the nearest point of the line: one coordinate along v instead of two.
static double *project(AvPlane *plane, const AvInts *points, const Vector *v) {
  double *scores = AV_NEW(double, points->len);
  for (int k = 0; k < points->len; k++) {
    const int p = points->items[k];
    const double along = av_plane_x(plane, p) * v->x + av_plane_y(plane, p) * v->y;
    av_plane_move(plane, p, along * v->x, along * v->y);
    scores[k] = along;
  }
  return scores;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "data", av_get(input, "plane"));
  AvInts points = {0};
  const AvJson *items = av_get(input, "points");
  for (int k = 0; k < av_len(items); k++) {
    av_push(&points, av_plane_add(plane, av_at_real(av_at(items, k), 0), av_at_real(av_at(items, k), 1)));
  }
  centre(plane, &points);
  const Covariance c = covariance(plane, &points);
  av_set(t, "variance of x", av_real(c.xx));
  av_set(t, "variance of y", av_real(c.yy));
  av_set(t, "covariance", av_real(c.xy));
  const AvJson *at = av_get(input, "start");
  const Vector start = {av_at_real(at, 0), av_at_real(at, 1)};
  const int max_iterations = (int)av_get_int(input, "max_iterations");
  const Vector v = first_component(plane, t, &c, start, max_iterations, av_get_real(input, "tolerance"));
  project(plane, &points, &v);
  if (c.xx + c.yy > 0.0) av_set(t, "share of variance kept", av_real(variance_along(&c, &v) / (c.xx + c.yy)));
}

ALGOVIZ_TOPIC("machine-learning/principal-component-analysis", run);

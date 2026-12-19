// DBSCAN: grow each cluster outward from points with enough close neighbours; what no cluster reaches is noise.
#include "algoviz/topic.h"

enum { UNVISITED = -2, NOISE = -1 };

// Every point within eps of point p, p itself included, in input order.
static AvInts neighbours(const AvPlane *plane, const int *points, int count, int p, double eps) {
  AvInts near = {0};
  for (int q = 0; q < count; q++) {
    const double dx = av_plane_x(plane, points[q]) - av_plane_x(plane, points[p]);
    const double dy = av_plane_y(plane, points[q]) - av_plane_y(plane, points[p]);
    if (dx * dx + dy * dy <= eps * eps) av_push(&near, q);
  }
  return near;
}

enum { kSides = 40 };

// Positions around a circle, close enough together to draw it: kSides points as x0, y0, x1, y1, ...
static const double *circle(double cx, double cy, double radius) {
  double *around = AV_NEW(double, 2 * kSides);
  for (int s = 0; s < kSides; s++) {
    const double angle = 2.0 * AV_PI * s / kSides;
    around[2 * s] = cx + radius * av_cos(angle);
    around[2 * s + 1] = cy + radius * av_sin(angle);
  }
  return around;
}

// One run of DBSCAN over the points of a plane.
typedef struct {
  AvPlane *plane;
  AvQueue *queue;
  AvTracer *t;
  const int *points;
  int count;
  double eps;
  int min_points;
  int *labels;  // the cluster of each point, or NOISE
  bool *core;
  int clusters;
} Dbscan;

// Count the points within eps of p. With at least min_points, p is a core point: put them in *near and return
// true. Otherwise false.
static bool dense_around(Dbscan *d, int p, AvInts *near) {
  const int centre = d->points[p];
  const char *reach = av_format("reach of point %d", p);
  av_plane_path(d->plane, reach, circle(av_plane_x(d->plane, centre), av_plane_y(d->plane, centre), d->eps), kSides,
                true, NULL);
  *near = neighbours(d->plane, d->points, d->count, p, d->eps);
  const int count = near->len;
  av_set(d->t, "neighbours", av_int(count));
  if (count < d->min_points) {
    av_plane_path(d->plane, reach, NULL, 0, false, NULL);
    return false;
  }
  d->core[p] = true;
  return true;
}

// The neighbours of a core point belong to its cluster. Those not seen before will be examined in turn.
static void claim(Dbscan *d, const AvInts *near, int cluster) {
  for (int k = 0; k < near->len; k++) {
    const int q = near->items[k];
    if (d->labels[q] == NOISE) {
      // Seen before and found not to be a core point: it joins as a border point, and the search stops there.
      d->labels[q] = cluster;
      av_plane_mark(d->plane, d->points[q], "idle");
      av_plane_group(d->plane, d->points[q], cluster);
    } else if (d->labels[q] == UNVISITED) {
      d->labels[q] = cluster;
      av_plane_group(d->plane, d->points[q], cluster);
      av_plane_mark(d->plane, d->points[q], "frontier");
      av_queue_push(d->queue, q);
    }
  }
}

// Label every point with the number of its cluster, or with NOISE.
static const int *cluster_points(Dbscan *d) {
  for (int p = 0; p < d->count; p++) {
    if (d->labels[p] != UNVISITED) continue;
    AvInts near = {0};
    if (!dense_around(d, p, &near)) {
      d->labels[p] = NOISE;  // for now: a cluster found later may still reach it
      av_plane_mark(d->plane, d->points[p], "rejected");
      continue;
    }
    // A core point that belongs to no cluster yet starts a new one.
    const int cluster = d->clusters;
    d->clusters++;
    av_set(d->t, "clusters", av_int(d->clusters));
    d->labels[p] = cluster;
    av_plane_group(d->plane, d->points[p], cluster);
    claim(d, &near, cluster);
    while (!av_queue_empty(d->queue)) {
      const int q = av_queue_pop(d->queue);
      av_plane_mark(d->plane, d->points[q], "idle");
      if (dense_around(d, q, &near)) claim(d, &near, cluster);  // a core point: the cluster grows through it
    }
  }
  return d->labels;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "data", av_get(input, "plane"));
  const AvJson *items = av_get(input, "points");
  const int count = av_len(items);
  int *points = AV_NEW(int, count);
  for (int k = 0; k < count; k++) {
    points[k] = av_plane_add(plane, av_at_real(av_at(items, k), 0), av_at_real(av_at(items, k), 1));
  }
  AvQueue *queue = av_queue(t, "to visit", NULL);
  const double eps = av_get_real(input, "eps");
  const int min_points = (int)av_get_int(input, "min_points");
  av_set(t, "eps", av_real(eps));
  av_set(t, "min_points", av_int(min_points));
  Dbscan search = {plane, queue, t, points, count, eps, min_points, AV_NEW(int, count), AV_NEW(bool, count), 0};
  for (int p = 0; p < count; p++) search.labels[p] = UNVISITED;
  const int *labels = cluster_points(&search);
  int core = 0;
  int border = 0;
  int noise = 0;
  for (int p = 0; p < count; p++) {
    if (search.core[p]) {
      core++;
    } else if (labels[p] == NOISE) {
      noise++;
    } else {
      border++;
    }
  }
  av_set(t, "neighbours", av_null());
  av_set(t, "core points", av_int(core));
  av_set(t, "border points", av_int(border));
  av_set(t, "noise points", av_int(noise));
}

ALGOVIZ_TOPIC("machine-learning/dbscan", run);

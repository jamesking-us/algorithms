// Worley noise (cellular noise): the distance from each point to the nearest of a few random feature points.
//
// Scatter feature points at random. The noise at a point p is built from F1(p), the distance to the nearest feature
// point, and F2(p), the distance to the second nearest. F1 is 0 at every feature point and rises away from it, like
// cells seen under a microscope; F2 - F1 is 0 exactly where two features are equally near, so it draws the borders
// between the cells (the Voronoi diagram) and is large in their middles. Distances are Euclidean, computed with the
// exact-everywhere `fmath`, or Manhattan (|dx| + |dy|), which makes the cells diamond-cornered.
#include <math.h>

#include "algoviz/topic.h"

typedef struct {
  const double *x;
  const double *y;
  int count;
} Features;

// How far apart two points are that differ by (dx, dy).
static double distance(const char *metric, double dx, double dy) {
  if (strcmp(metric, "manhattan") == 0) return fabs(dx) + fabs(dy);
  const double squared = dx * dx + dy * dy;
  if (squared == 0.0) return 0.0;
  return av_exp(0.5 * av_log(squared));  // the square root, the same in every language
}

// The nearest and second-nearest features to (x, y) and their distances F1 and F2.
typedef struct {
  int first;
  int second;
  double f1;
  double f2;
} Nearest;

// Ties go to the feature listed first. With a single feature there is no second: it is -1 and F2 is F1.
static Nearest two_nearest(const Features *features, const char *metric, double x, double y) {
  Nearest near = {-1, -1, 0.0, 0.0};
  for (int k = 0; k < features->count; k++) {
    const double d = distance(metric, x - features->x[k], y - features->y[k]);
    if (near.first < 0 || d < near.f1) {
      near.second = near.first;
      near.f2 = near.f1;
      near.first = k;
      near.f1 = d;
    } else if (near.second < 0 || d < near.f2) {
      near.second = k;
      near.f2 = d;
    }
  }
  if (near.second < 0) near.f2 = near.f1;
  return near;
}

typedef struct {
  const Features *features;
  const char *metric;
  const char *pattern;
} NoiseContext;

// F1 or F2 - F1 at (x, y).
static double noise(void *context, double x, double y) {
  const NoiseContext *n = context;
  const Nearest near = two_nearest(n->features, n->metric, x, y);
  return strcmp(n->pattern, "F1") == 0 ? near.f1 : near.f2 - near.f1;
}

// Fill the table with the noise at the centre of every unit square, moving a probe over the plane and joining it to
// the features it measures from, then colour the whole plane with the noise.
static void worley(AvPlane *plane, AvGrid *table, const Features *features, const char *metric, const char *pattern,
                   int size) {
  const int probe = av_plane_add_labelled(plane, 0.5, 0.5, "sample", "diamond");
  for (int r = 0; r < size; r++) {
    const double y = size - r - 0.5;  // the table's top row is the top of the plane
    for (int c = 0; c < size; c++) {
      const double x = c + 0.5;
      av_plane_move(plane, probe, x, y);
      const Nearest near = two_nearest(features, metric, x, y);
      av_plane_pair(plane, probe, near.first);
      if (strcmp(pattern, "F1") == 0) {
        av_grid_set_real(table, r, c, near.f1);
      } else {
        if (near.second >= 0) {
          av_plane_pair(plane, probe, near.second);
        }
        av_grid_set_real(table, r, c, near.f2 - near.f1);
      }
    }
  }
  av_plane_remove(plane, probe);
  NoiseContext context = {features, metric, pattern};
  av_plane_field(plane, 4 * size + 1, 4 * size + 1, noise, &context, false);
}

static void run(const AvJson *input, AvTracer *t) {
  const int size = (int)av_get_int(input, "size");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  AvJson *spec = av_json_object();
  av_json_put(spec, "x_min", av_int(0));
  av_json_put(spec, "x_max", av_int(size));
  av_json_put(spec, "y_min", av_int(0));
  av_json_put(spec, "y_max", av_int(size));
  AvPlane *plane = av_plane(t, "noise", spec);
  const int count = (int)av_get_int(input, "features");
  double *xs = AV_NEW(double, count);
  double *ys = AV_NEW(double, count);
  for (int k = 0; k < count; k++) {
    const double x = size * av_prng_next_double(&prng);
    const double y = size * av_prng_next_double(&prng);
    xs[k] = x;
    ys[k] = y;
    av_plane_add_labelled(plane, x, y, av_format("f%d", k), "dot");
  }
  const Features features = {xs, ys, count};
  const char **rows = AV_NEW(const char *, size);
  const char **cols = AV_NEW(const char *, size);
  for (int k = 0; k < size; k++) {
    rows[k] = av_format("%d.5", size - 1 - k);
    cols[k] = av_format("%d.5", k);
  }
  AvGrid *table = av_table(t, "samples", rows, size, cols, size);
  const char *metric = av_get_str(input, "metric");
  const char *pattern = av_get_str(input, "pattern");
  av_set(t, "pattern", av_str(pattern));
  av_set(t, "metric", av_str(metric));
  worley(plane, table, &features, metric, pattern, size);
}

ALGOVIZ_TOPIC("simulation/worley-noise", run);

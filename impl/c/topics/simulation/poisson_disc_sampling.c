// Poisson-disc sampling (Bridson's algorithm): random points, no two closer than r, packed until no more fit.
//
// An active list holds the points that may still have room around them. Repeatedly pick one at random and throw
// up to k candidates into the ring between r and 2r around it. A candidate is kept if no point lies within r of
// it; then it becomes active too. If all k candidates fail, the point is retired. A background grid of cells of
// side r / sqrt(2) holds at most one point per cell, so checking a candidate means looking at the 5 by 5 cells
// around it, not at every point.
#include "algoviz/topic.h"

static const double TAU = 6.283185307179586;
static const double SQRT2 = 1.4142135623730951;

// Twenty-four points round a circle (48 numbers, x0, y0, ...).
static const double *ring(double x, double y, double radius) {
  double *points = AV_NEW(double, 48);
  for (int k = 0; k < 24; k++) {
    points[2 * k] = x + radius * av_cos(TAU * k / 24);
    points[2 * k + 1] = y + radius * av_sin(TAU * k / 24);
  }
  return points;
}

typedef struct {
  AvPlane *plane;
  AvGrid *background;
  double radius;
  double cell;
  int *owner;  // owner[j * cols + i]: the point in a cell
  int rows;
  int cols;
} Sampler;

static Sampler sampler_new(AvPlane *plane, AvGrid *background, double radius, double cell) {
  Sampler s = {plane, background, radius, cell, AV_NEW(int, av_grid_rows(background) * av_grid_cols(background)),
               av_grid_rows(background), av_grid_cols(background)};
  for (int k = 0; k < s.rows * s.cols; k++) s.owner[k] = -1;
  return s;
}

// The background cell (column *i, row *j counted from the bottom) that holds the position.
static void cell_of(const Sampler *s, double x, double y, int *i, int *j) {
  *i = (int)((x - av_plane_x_min(s->plane)) / s->cell);
  *j = (int)((y - av_plane_y_min(s->plane)) / s->cell);
}

// A point closer than r to (x, y), or -1. Only the 5 by 5 cells around its cell can hold one.
static int conflict(const Sampler *s, double x, double y) {
  int i, j;
  cell_of(s, x, y, &i, &j);
  const int jj_lo = j - 2 > 0 ? j - 2 : 0;
  const int jj_hi = j + 3 < s->rows ? j + 3 : s->rows;
  const int ii_lo = i - 2 > 0 ? i - 2 : 0;
  const int ii_hi = i + 3 < s->cols ? i + 3 : s->cols;
  for (int jj = jj_lo; jj < jj_hi; jj++) {
    for (int ii = ii_lo; ii < ii_hi; ii++) {
      const int q = s->owner[jj * s->cols + ii];
      if (q >= 0) {
        const double dx = av_plane_x(s->plane, q) - x;
        const double dy = av_plane_y(s->plane, q) - y;
        if (dx * dx + dy * dy < s->radius * s->radius) {
          return q;
        }
      }
    }
  }
  return -1;
}

// Add a point, record it in its background cell and make it active.
static int keep(Sampler *s, double x, double y) {
  const int p = av_plane_add(s->plane, x, y);
  int i, j;
  cell_of(s, x, y, &i, &j);
  s->owner[j * s->cols + i] = p;
  av_grid_set(s->background, av_grid_rows(s->background) - 1 - j, i, p);  // the grid's top row is the top of the plane
  av_plane_mark(s->plane, p, "frontier");
  return p;
}

// Bridson's algorithm. Returns the points, in the order they were kept.
static AvInts poisson_disc(AvPlane *plane, AvGrid *background, AvTracer *t, double radius, int tries, AvPrng *prng) {
  Sampler sampler = sampler_new(plane, background, radius, radius / SQRT2);
  const double width = av_plane_x_max(plane) - av_plane_x_min(plane);
  const double height = av_plane_y_max(plane) - av_plane_y_min(plane);
  double x = av_plane_x_min(plane) + av_prng_next_double(prng) * width;
  double y = av_plane_y_min(plane) + av_prng_next_double(prng) * height;
  AvInts points = {0};
  av_push(&points, keep(&sampler, x, y));
  AvInts active = {0};
  av_push(&active, points.items[0]);
  av_set(t, "active", av_int(active.len));
  AvInts thrown = {0};  // candidates that failed, removed together at the end of the round
  while (active.len > 0) {
    const int k = av_prng_next_int(prng, active.len);
    const int p = active.items[k];
    av_plane_mark(plane, p, "active");
    av_plane_path(plane, "inner", ring(av_plane_x(plane, p), av_plane_y(plane, p), radius), 24, true, "active");
    av_plane_path(plane, "outer", ring(av_plane_x(plane, p), av_plane_y(plane, p), 2.0 * radius), 24, true,
                  "active");
    bool found = false;
    thrown.len = 0;
    for (int attempt = 0; attempt < tries; attempt++) {
      const double angle = TAU * av_prng_next_double(prng);
      const double distance = radius * (1.0 + av_prng_next_double(prng));
      x = av_plane_x(plane, p) + distance * av_cos(angle);
      y = av_plane_y(plane, p) + distance * av_sin(angle);
      if (!(av_plane_x_min(plane) <= x && x < av_plane_x_max(plane) && av_plane_y_min(plane) <= y &&
            y < av_plane_y_max(plane))) {
        continue;  // outside the plane: a wasted try
      }
      const int q = conflict(&sampler, x, y);
      if (q < 0) {
        const int kept = keep(&sampler, x, y);
        av_push(&points, kept);
        av_push(&active, kept);
        found = true;
        break;
      }
      const int candidate = av_plane_add(plane, x, y);
      av_plane_pair(plane, candidate, q);  // too close to q
      av_push(&thrown, candidate);
    }
    if (thrown.len > 0) {
      av_plane_remove_all(plane, thrown.items, thrown.len);
    }
    if (found) {
      av_plane_mark(plane, p, "frontier");
    } else {
      active.items[k] = av_last(&active);  // no room around p: retire it
      active.len--;
      av_plane_mark(plane, p, "done");
    }
    av_set(t, "active", av_int(active.len));
    av_set(t, "points", av_int(points.len));
  }
  av_plane_path(plane, "inner", NULL, 0, false, NULL);
  av_plane_path(plane, "outer", NULL, 0, false, NULL);
  return points;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Active");
  av_legend(t, "active", "Throwing around this point");
  av_legend(t, "done", "Retired: no room left");
  AvPlane *plane = av_plane(t, "plane", av_get(input, "plane"));
  const double radius = av_get_real(input, "radius");
  const int tries = (int)av_get_int(input, "tries");
  const double cell = radius / SQRT2;
  const int cols = (int)((av_plane_x_max(plane) - av_plane_x_min(plane)) / cell) + 1;
  const int rows = (int)((av_plane_y_max(plane) - av_plane_y_min(plane)) / cell) + 1;
  AvJson *spec = av_json_object();
  AvJson *cells = av_json_put(spec, "cells", av_json(av_json_array()));
  char *line = AV_NEW(char, cols + 1);
  memset(line, '.', (size_t)cols);
  for (int r = 0; r < rows; r++) {
    av_json_push(cells, av_str(line));
  }
  AvGrid *background = av_grid(t, "background", spec);
  av_set(t, "r", av_real(radius));
  av_set(t, "k", av_int(tries));
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  poisson_disc(plane, background, t, radius, tries, &prng);
}

ALGOVIZ_TOPIC("simulation/poisson-disc-sampling", run);

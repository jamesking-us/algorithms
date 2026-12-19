// Cross-entropy method: sample from a Gaussian, keep the best samples, refit the Gaussian to them, repeat.
#include <math.h>

#include "algoviz/topic.h"

enum { OUTLINE = 24 };  // corners of the polygon drawn for the Gaussian's outline

typedef struct {
  double cx, cy, tall, wide;
} Hill;

typedef struct {
  const Hill *hills;
  int count;
} Landscape;

// The landscape: a sum of smooth hills. Higher is better.
static double height(const Landscape *land, double x, double y) {
  double total = 0.0;
  for (int k = 0; k < land->count; k++) {
    const Hill *hill = &land->hills[k];
    const double dx = x - hill->cx;
    const double dy = y - hill->cy;
    total += hill->tall * av_exp(-(dx * dx + dy * dy) / (2.0 * hill->wide * hill->wide));
  }
  return total;
}

// The landscape as a field over the plane.
static double field(void *context, double x, double y) { return height(context, x, y); }

// The hills given in the input.
static Landscape read_hills(const AvJson *given) {
  Hill *hills = AV_NEW(Hill, av_len(given));
  for (int k = 0; k < av_len(given); k++) {
    const AvJson *hill = av_at(given, k);
    hills[k] = (Hill){av_at_real(hill, 0), av_at_real(hill, 1), av_at_real(hill, 2), av_at_real(hill, 3)};
  }
  return (Landscape){hills, av_len(given)};
}

// The square root by Newton's iteration, written out so that all four languages get the same digits.
// Starting above the root, each step at least halves the distance to it, and 60 steps are plenty for the
// spreads and radii met here. In your own code, call sqrt.
static double square_root(double value) {
  if (value <= 0.0) return 0.0;
  double root = (value + 1.0) / 2.0;  // never below the true root
  for (int step = 0; step < 60; step++) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

// Two independent standard normal numbers from two uniform ones (the Box-Muller transform).
static void gaussian_pair(AvPrng *prng, double *zx, double *zy) {
  const double u = 1.0 - av_prng_next_double(prng);  // in (0, 1], so its logarithm is finite
  const double v = av_prng_next_double(prng);
  const double radius = square_root(-2.0 * av_log(u));
  const double angle = 2.0 * AV_PI * v;
  *zx = radius * av_cos(angle);
  *zy = radius * av_sin(angle);
}

// The ellipse two spreads out from the mean along each axis: most samples land inside it.
static double *outline(double mx, double my, double sx, double sy) {
  double *points = AV_NEW(double, 2 * OUTLINE);
  for (int k = 0; k < OUTLINE; k++) {
    const double angle = 2.0 * AV_PI * k / OUTLINE;
    points[2 * k] = mx + 2.0 * sx * av_cos(angle);
    points[2 * k + 1] = my + 2.0 * sy * av_sin(angle);
  }
  return points;
}

// Sample numbers from the highest value to the lowest. Of equal values the earlier sample comes first.
static int *best_first(const double *values, int n) {
  int *order = AV_NEW(int, n);
  for (int i = 0; i < n; i++) order[i] = i;
  for (int i = 1; i < n; i++) {
    for (int k = i; k > 0 && values[order[k]] > values[order[k - 1]]; k--) {
      const int swap = order[k];
      order[k] = order[k - 1];
      order[k - 1] = swap;
    }
  }
  return order;
}

// Run the given number of generations; the final mean is marked.
static void cross_entropy(AvPlane *plane, AvPlot *chart, AvTracer *t, const Landscape *land, double mean_x,
                          double mean_y, double spread_x, double spread_y, int samples, int elite, double smoothing,
                          int generations, AvPrng *prng) {
  double mx = mean_x;
  double my = mean_y;
  double sx = spread_x;
  double sy = spread_y;
  const int centre = av_plane_add_labelled(plane, mx, my, "mean", "diamond");
  av_plane_path(plane, "two spreads", outline(mx, my, sx, sy), OUTLINE, true, "frontier");
  int *population = AV_NEW(int, samples);
  int count = 0;
  double *values = AV_NEW(double, samples);
  AvInts chosen_points = {0};
  AvInts other_points = {0};

  for (int generation = 1; generation <= generations; generation++) {
    av_set(t, "generation", av_int(generation));
    av_plane_remove_all(plane, population, count);
    // Sample a generation from the current Gaussian, kept on the map.
    count = 0;
    for (int s = 0; s < samples; s++) {
      double zx, zy;
      gaussian_pair(prng, &zx, &zy);
      const double x = fmin(fmax(mx + sx * zx, av_plane_x_min(plane)), av_plane_x_max(plane));
      const double y = fmin(fmax(my + sy * zy, av_plane_y_min(plane)), av_plane_y_max(plane));
      population[count++] = av_plane_add(plane, x, y);
      values[s] = height(land, x, y);
    }

    // Keep the elite: the best `elite` samples.
    const int *order = best_first(values, samples);
    chosen_points.len = 0;
    other_points.len = 0;
    for (int k = 0; k < samples; k++) av_push(k < elite ? &chosen_points : &other_points, population[order[k]]);
    av_plane_mark_all(plane, chosen_points.items, chosen_points.len, "done");
    av_plane_mark_all(plane, other_points.items, other_points.len, "rejected");
    av_plot_add(chart, "best sample", generation, values[order[0]]);

    // Refit: the mean and spread of the elite, blended with the old ones by the smoothing weight.
    double sum_x = 0.0;
    double sum_y = 0.0;
    for (int k = 0; k < elite; k++) {
      sum_x += av_plane_x(plane, population[order[k]]);
      sum_y += av_plane_y(plane, population[order[k]]);
    }
    const double fit_x = sum_x / elite;
    const double fit_y = sum_y / elite;
    double square_x = 0.0;
    double square_y = 0.0;
    for (int k = 0; k < elite; k++) {
      const double dx = av_plane_x(plane, population[order[k]]) - fit_x;
      const double dy = av_plane_y(plane, population[order[k]]) - fit_y;
      square_x += dx * dx;
      square_y += dy * dy;
    }
    mx = smoothing * fit_x + (1.0 - smoothing) * mx;
    my = smoothing * fit_y + (1.0 - smoothing) * my;
    sx = smoothing * square_root(square_x / elite) + (1.0 - smoothing) * sx;
    sy = smoothing * square_root(square_y / elite) + (1.0 - smoothing) * sy;
    av_plane_move(plane, centre, mx, my);
    av_plane_path(plane, "two spreads", outline(mx, my, sx, sy), OUTLINE, true, "frontier");
    av_set(t, "spread x", av_real(sx));
    av_set(t, "spread y", av_real(sy));
    av_plot_add(chart, "height at the mean", generation, height(land, mx, my));
  }

  av_plane_mark(plane, centre, "path");
}

static void run(const AvJson *input, AvTracer *t) {
  Landscape land = read_hills(av_get(input, "hills"));
  AvPlane *plane = av_plane(t, "landscape", av_get(input, "plane"));
  av_plane_field(plane, 33, 33, field, &land, true);
  av_legend(t, "done", "Elite");
  av_legend(t, "rejected", "Not elite");
  av_legend(t, "frontier", "Two spreads from the mean");
  const char *series[] = {"best sample", "height at the mean"};
  AvPlot *chart = av_plot(t, "progress", series, 2, "generation", "height");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  cross_entropy(plane, chart, t, &land, av_at_real(av_get(input, "mean"), 0), av_at_real(av_get(input, "mean"), 1),
                av_at_real(av_get(input, "spread"), 0), av_at_real(av_get(input, "spread"), 1),
                (int)av_get_int(input, "samples"), (int)av_get_int(input, "elite"), av_get_real(input, "smoothing"),
                (int)av_get_int(input, "generations"), &prng);
}

ALGOVIZ_TOPIC("optimization/cross-entropy-method", run);

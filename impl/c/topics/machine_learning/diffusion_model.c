// Denoising diffusion: destroy a shape with noise a little at a time, then make new samples by undoing it.
//
// Forward, each step shrinks every point slightly and adds Gaussian noise, until the shape is a blob.
// Backward, generation starts from fresh noise and steps back; each step needs the score, the direction in
// which the noised data are more likely. A real model learns the score with a network. Here the data are a
// few known points, so the noised data are exactly a mixture of Gaussians and its score is computed in closed
// form: no network is trained.
#include "algoviz/topic.h"

typedef struct {
  double x, y;
} Point;

// Newton's method for the square root, written out so every language rounds the same way.
static double square_root(double x) {
  if (x <= 0.0) return 0.0;
  double guess = x > 1.0 ? x : 1.0;
  for (int k = 0; k < 60; k++) guess = 0.5 * (guess + x / guess);
  return guess;
}

// How much noise each step adds. beta[t] rises in a straight line; signal[t] is what is left of the data.
typedef struct {
  int steps;
  double *beta;    // index 0 is the clean data: no noise yet
  double *signal;  // the product of (1 - beta) so far, usually written alpha-bar
} Schedule;

static Schedule new_schedule(int count, double first, double last) {
  Schedule schedule = {count, AV_NEW(double, count + 1), AV_NEW(double, count + 1)};
  schedule.beta[0] = 0.0;
  schedule.signal[0] = 1.0;
  for (int t = 1; t <= count; t++) {
    const double b = count == 1 ? first : first + (last - first) * (t - 1) / (count - 1);
    schedule.beta[t] = b;
    schedule.signal[t] = schedule.signal[t - 1] * (1.0 - b);
  }
  return schedule;
}

// One forward step: keep sqrt(1 - beta) of the point and add noise of variance beta.
static Point noise_step(double x, double y, double beta, AvPrng *prng) {
  const double keep = square_root(1.0 - beta);
  const double spread = square_root(beta);
  const double noise_x = av_prng_next_gaussian(prng);
  const double noise_y = av_prng_next_gaussian(prng);
  return (Point){keep * x + spread * noise_x, keep * y + spread * noise_y};
}

// The exact score of the noised data at (x, y): the slope of the log of their density.
// After noising, data point d is a Gaussian centred on sqrt(signal) * d with variance 1 - signal. The score
// of that mixture points from (x, y) towards a weighted average of the centres, nearer ones weighing more.
static Point score(double x, double y, const Point *data, int n, double signal, double *exponents) {
  const double scale = square_root(signal);
  const double variance = 1.0 - signal;
  for (int k = 0; k < n; k++) {
    const double dx = x - scale * data[k].x;
    const double dy = y - scale * data[k].y;
    exponents[k] = -(dx * dx + dy * dy) / (2.0 * variance);
  }
  double top = exponents[0];
  for (int k = 0; k < n; k++) {
    if (top < exponents[k]) top = exponents[k];
  }
  double total = 0.0;
  double mean_x = 0.0;
  double mean_y = 0.0;
  for (int k = 0; k < n; k++) {
    const double weight = av_exp(exponents[k] - top);
    total += weight;
    mean_x += weight * scale * data[k].x;
    mean_y += weight * scale * data[k].y;
  }
  return (Point){(mean_x / total - x) / variance, (mean_y / total - y) / variance};
}

// One backward step from level t to t - 1: move along the score, undo the shrinking, add a little noise back.
static Point denoise_step(double x, double y, const Point *data, int n, const Schedule *schedule, int t, AvPrng *prng,
                          double *exponents) {
  const double beta = schedule->beta[t];
  const Point s = score(x, y, data, n, schedule->signal[t], exponents);
  const double grow = square_root(1.0 - beta);
  const double mean_x = (x + beta * s.x) / grow;
  const double mean_y = (y + beta * s.y) / grow;
  if (t == 1) return (Point){mean_x, mean_y};  // the last step adds no noise
  const double spread = square_root(beta);
  const double noise_x = av_prng_next_gaussian(prng);
  const double noise_y = av_prng_next_gaussian(prng);
  return (Point){mean_x + spread * noise_x, mean_y + spread * noise_y};
}

// The mean squared distance from each point to the nearest data point, shrunk as that noise level shrinks it.
// At level 0 this is the distance to the data themselves: 0 when every point sits on the shape.
static double distance_to_data(const Point *cloud, int count, const Point *data, int n, double signal) {
  const double scale = square_root(signal);
  double total = 0.0;
  for (int i = 0; i < count; i++) {
    double best = -1.0;
    for (int k = 0; k < n; k++) {
      const double dx = cloud[i].x - scale * data[k].x;
      const double dy = cloud[i].y - scale * data[k].y;
      const double square = dx * dx + dy * dy;
      if (best < 0.0 || square < best) best = square;
    }
    total += best;
  }
  return total / (double)count;
}

static void show(AvPlane *plane, const int *points, const Point *cloud, int count) {
  for (int i = 0; i < count; i++) av_plane_move(plane, points[i], cloud[i].x, cloud[i].y);
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *given = av_get(input, "data");
  const int n = av_len(given);
  Point *data = AV_NEW(Point, n);
  for (int k = 0; k < n; k++) data[k] = (Point){av_at_real(av_at(given, k), 0), av_at_real(av_at(given, k), 1)};
  double *exponents = AV_NEW(double, n);
  const int steps = (int)av_get_int(input, "steps");
  const int every = (int)av_get_int(input, "every");
  const Schedule schedule = new_schedule(steps, av_get_real(input, "beta_first"), av_get_real(input, "beta_last"));
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  av_legend(t, "target", "Data");
  av_legend(t, "active", "Sample");

  // Forward: the data themselves are noised, step by step.
  AvPlane *noising = av_plane(t, "noising", av_get(input, "plane"));
  AvPlot *chart = av_plot(t, "distance", ((const char *[]){"noising", "sampling"}), 2, "noise level",
                          "squared distance to the nearest data point");
  Point *cloud = AV_NEW(Point, n);
  for (int k = 0; k < n; k++) cloud[k] = data[k];
  int *points = AV_NEW(int, n);
  for (int k = 0; k < n; k++) points[k] = av_plane_add(noising, cloud[k].x, cloud[k].y);
  av_plane_mark_all(noising, points, n, "target");
  av_set(t, "noise level", av_int(0));
  av_plot_add(chart, "noising", 0, 0.0);
  for (int level = 1; level <= steps; level++) {
    for (int k = 0; k < n; k++) cloud[k] = noise_step(cloud[k].x, cloud[k].y, schedule.beta[level], &prng);
    if (level % every == 0 || level == steps) {
      av_set(t, "noise level", av_int(level));
      av_set(t, "signal left", av_real(schedule.signal[level]));
      show(noising, points, cloud, n);
      av_plot_add(chart, "noising", level, distance_to_data(cloud, n, data, n, schedule.signal[level]));
    }
  }
  av_note(t, "The shape is gone: what is left is almost pure noise, whatever the data were");

  // Backward: start from fresh noise and step back with the score of the noised data.
  AvPlane *sampling = av_plane(t, "sampling", av_get(input, "plane"));
  int *shape = AV_NEW(int, n);
  for (int k = 0; k < n; k++) shape[k] = av_plane_add_labelled(sampling, data[k].x, data[k].y, NULL, "diamond");
  av_plane_mark_all(sampling, shape, n, "target");
  const int count = (int)av_get_int(input, "samples");
  Point *drawn = AV_NEW(Point, count);
  for (int i = 0; i < count; i++) {
    const double x = av_prng_next_gaussian(&prng);
    const double y = av_prng_next_gaussian(&prng);
    drawn[i] = (Point){x, y};
  }
  int *samples = AV_NEW(int, count);
  for (int i = 0; i < count; i++) samples[i] = av_plane_add(sampling, drawn[i].x, drawn[i].y);
  av_plane_mark_all(sampling, samples, count, "active");
  av_set(t, "noise level", av_int(steps));
  av_set(t, "signal left", av_real(schedule.signal[steps]));
  av_plot_add(chart, "sampling", steps, distance_to_data(drawn, count, data, n, schedule.signal[steps]));
  for (int level = steps; level >= 1; level--) {
    for (int i = 0; i < count; i++) {
      drawn[i] = denoise_step(drawn[i].x, drawn[i].y, data, n, &schedule, level, &prng, exponents);
    }
    if ((level - 1) % every == 0) {
      const int at = level - 1;
      av_set(t, "noise level", av_int(level - 1));
      av_set(t, "signal left", av_real(schedule.signal[at]));
      show(sampling, samples, drawn, count);
      av_plot_add(chart, "sampling", level - 1, distance_to_data(drawn, count, data, n, schedule.signal[at]));
    }
  }
  const double off = distance_to_data(drawn, count, data, n, 1.0);
  av_set(t, "distance to the data", av_real(off));
  if (off < 0.01) {
    av_note(t, "Every sample has landed on the shape, at or right beside a data point: the exact score of a small data set can only give that data back");
  } else {
    av_note(t, "The steps were too coarse: the samples stop short of the shape, between the data points");
  }
}

ALGOVIZ_TOPIC("machine-learning/diffusion-model", run);

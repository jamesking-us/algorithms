// Gaussian mixture by expectation-maximisation: share each point among bell curves, then refit each curve to its share.
#include "algoviz/topic.h"

// The colour of group k on the plane is the colour of state COLOURS[k], so a curve can match its points.
static const char *const COLOURS[] = {"tree", "active", "done", "pivot"};
enum { SAMPLES = 51 };

// A weighted sum of one-dimensional normal distributions.
typedef struct {
  int count;
  double *means;
  double *variances;
  double *weights;
} Mixture;

// log(weight_k · N(x | mean_k, variance_k)): the log of component k's share of the density at x.
static double log_part(const Mixture *mixture, int k, double x) {
  const double log_two_pi = av_log(2.0 * AV_PI);
  const double gap = x - mixture->means[k];
  return av_log(mixture->weights[k]) - 0.5 * log_two_pi - 0.5 * av_log(mixture->variances[k]) -
         gap * gap / (2.0 * mixture->variances[k]);
}

static double part(const Mixture *mixture, int k, double x) { return av_exp(log_part(mixture, k, x)); }

// Component k's weighted density, sampled across the plane, as x0, y0, x1, y1, ... With k = -1, the whole mixture.
static const double *curve(const AvPlane *plane, const Mixture *mixture, int k) {
  double *line = AV_NEW(double, 2 * SAMPLES);
  for (int s = 0; s < SAMPLES; s++) {
    const double x = av_plane_x_min(plane) + (av_plane_x_max(plane) - av_plane_x_min(plane)) * s / (SAMPLES - 1);
    double y = 0.0;
    if (k >= 0) {
      y = part(mixture, k, x);
    } else {
      for (int j = 0; j < mixture->count; j++) y += part(mixture, j, x);
    }
    line[2 * s] = x;
    line[2 * s + 1] = y;
  }
  return line;
}

// E step: each component's responsibility for each point, and the log-likelihood of the data.
//
// The responsibility of component k for point i is its share of the density at x_i. The
// shares are worked out from logarithms, shifted by the largest, so that none underflows.
// `resp` is count x n, row-major: resp[k * n + i].
static double expectation(const double *xs, int n, const Mixture *mixture, AvGrid *shares, double *resp) {
  const int count = mixture->count;
  double log_likelihood = 0.0;
  double *logs = AV_NEW(double, count);
  for (int i = 0; i < n; i++) {
    for (int k = 0; k < count; k++) logs[k] = log_part(mixture, k, xs[i]);
    double top = logs[0];
    for (int k = 1; k < count; k++) {
      if (logs[k] > top) top = logs[k];
    }
    double total = 0.0;
    for (int k = 0; k < count; k++) {
      resp[k * n + i] = av_exp(logs[k] - top);
      total += resp[k * n + i];
    }
    for (int k = 0; k < count; k++) {
      resp[k * n + i] /= total;
      av_grid_set_real(shares, k, i, resp[k * n + i]);
    }
    log_likelihood += top + av_log(total);
  }
  return log_likelihood;
}

// M step: refit every component to the points, each point counted by the component's responsibility for it.
static void maximisation(const double *xs, int n, const double *resp, Mixture *mixture, double variance_floor) {
  for (int k = 0; k < mixture->count; k++) {
    double amount = 0.0;
    double weighted_sum = 0.0;
    for (int i = 0; i < n; i++) {
      amount += resp[k * n + i];
      weighted_sum += resp[k * n + i] * xs[i];
    }
    if (amount < 1e-12) continue;  // a component that explains nothing keeps its old parameters
    const double mean = weighted_sum / amount;
    double spread = 0.0;
    for (int i = 0; i < n; i++) {
      const double gap = xs[i] - mean;
      spread += resp[k * n + i] * gap * gap;
    }
    mixture->means[k] = mean;
    // A component that shrinks onto one point would have zero variance and infinite density.
    double variance = spread / amount;
    if (variance < variance_floor) variance = variance_floor;
    mixture->variances[k] = variance;
    mixture->weights[k] = amount / (double)n;
  }
}

// Alternate the two steps until the log-likelihood stops rising. Return the last log-likelihood.
//
// The first `detailed` iterations show every responsibility; after that only the curves and
// the parameters are shown, and the responsibilities once more at the end.
static double em(AvPlane *plane, AvGrid *shares, AvGrid *parameters, AvPlot *chart, AvTracer *t, const int *points,
                 int n, Mixture *mixture, double variance_floor, int iterations, double tolerance, int detailed) {
  double *xs = AV_NEW(double, n);
  for (int i = 0; i < n; i++) xs[i] = av_plane_x(plane, points[i]);
  const int count = mixture->count;
  int *centres = AV_NEW(int, count);
  for (int k = 0; k < count; k++) {
    av_plane_path(plane, av_format("component %d", k + 1), curve(plane, mixture, k), SAMPLES, false, COLOURS[k]);
    const double height = part(mixture, k, mixture->means[k]);
    centres[k] = av_plane_add_labelled(plane, mixture->means[k], height, av_format("mean %d", k + 1), "diamond");
    av_plane_group(plane, centres[k], k);
  }
  av_plane_path(plane, "mixture", curve(plane, mixture, -1), SAMPLES, false, "frontier");
  int *owner = AV_NEW(int, n);
  for (int i = 0; i < n; i++) owner[i] = -1;
  double previous = 0.0;
  double log_likelihood = 0.0;
  double *resp = AV_NEW(double, count * n);
  bool skipped = false;
  for (int iteration = 1; iteration <= iterations; iteration++) {
    av_set(t, "iteration", av_int(iteration));
    if (iteration == detailed + 1) {
      av_note(t, "Skipping ahead: from here on the responsibilities are worked out without being shown");
    }
    if (iteration > detailed) {
      skipped = true;
      av_pause(t);
    }
    log_likelihood = expectation(xs, n, mixture, shares, resp);
    av_resume(t);
    // Colour each point by the component most responsible for it.
    for (int i = 0; i < n; i++) {
      int best = 0;
      for (int k = 1; k < count; k++) {
        if (resp[k * n + i] > resp[best * n + i]) best = k;
      }
      if (best != owner[i]) {
        owner[i] = best;
        av_plane_group(plane, points[i], best);
      }
    }
    av_plot_add(chart, "log-likelihood", iteration - 1, log_likelihood);
    if (iteration > 1 && log_likelihood - previous < tolerance) {
      av_note(t, "The log-likelihood rose by less than the tolerance: converged");
      break;
    }
    previous = log_likelihood;

    maximisation(xs, n, resp, mixture, variance_floor);
    for (int k = 0; k < count; k++) {
      av_grid_set_real(parameters, 0, k, mixture->means[k]);
      av_grid_set_real(parameters, 1, k, mixture->variances[k]);
      av_grid_set_real(parameters, 2, k, mixture->weights[k]);
      av_plane_path(plane, av_format("component %d", k + 1), curve(plane, mixture, k), SAMPLES, false, COLOURS[k]);
      const double height = part(mixture, k, mixture->means[k]);
      av_plane_move(plane, centres[k], mixture->means[k], height);
    }
    av_plane_path(plane, "mixture", curve(plane, mixture, -1), SAMPLES, false, "frontier");
  }
  if (skipped) {
    for (int i = 0; i < n; i++) {
      for (int k = 0; k < count; k++) av_grid_set_real(shares, k, i, resp[k * n + i]);
    }
  }
  return log_likelihood;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *means = av_get(input, "means");
  const int count = av_len(means);
  Mixture mixture = {count, AV_NEW(double, count), AV_NEW(double, count), AV_NEW(double, count)};
  for (int k = 0; k < count; k++) mixture.means[k] = av_at_real(means, k);
  for (int k = 0; k < count; k++) av_legend(t, COLOURS[k], av_format("Component %d", k + 1));
  av_legend(t, "frontier", "Mixture");
  AvPlane *plane = av_plane(t, "data", av_get(input, "plane"));
  const AvJson *xs = av_get(input, "points");
  const int n = av_len(xs);
  int *points = AV_NEW(int, n);
  for (int i = 0; i < n; i++) points[i] = av_plane_add(plane, av_at_real(xs, i), 0.0);
  const char **names = AV_NEW(const char *, count + 1);
  for (int k = 0; k < count; k++) names[k] = av_format("%d", k + 1);
  const char **columns = AV_NEW(const char *, n + 1);
  for (int i = 0; i < n; i++) columns[i] = av_format("%d", i + 1);
  AvGrid *shares = av_table(t, "responsibility", names, count, columns, n);
  static const char *const rows[] = {"mean", "variance", "weight"};
  AvGrid *parameters = av_table(t, "parameters", rows, 3, names, count);
  for (int k = 0; k < count; k++) mixture.variances[k] = av_get_real(input, "variance");
  for (int k = 0; k < count; k++) mixture.weights[k] = 1.0 / count;
  for (int k = 0; k < count; k++) {
    av_grid_set_real(parameters, 0, k, mixture.means[k]);
    av_grid_set_real(parameters, 1, k, mixture.variances[k]);
    av_grid_set_real(parameters, 2, k, mixture.weights[k]);
  }
  static const char *const series[] = {"log-likelihood"};
  AvPlot *chart = av_plot(t, "likelihood", series, 1, "iteration", "log-likelihood");
  em(plane, shares, parameters, chart, t, points, n, &mixture, av_get_real(input, "min_variance"),
     (int)av_get_int(input, "iterations"), av_get_real(input, "tolerance"), (int)av_get_int(input, "detailed"));
}

ALGOVIZ_TOPIC("machine-learning/gaussian-mixture-em", run);

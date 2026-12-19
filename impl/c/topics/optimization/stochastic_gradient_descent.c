// Stochastic gradient descent: fit a line by stepping on the slope of a few random points at a time, beside
// full-batch descent.
#include <string.h>

#include "algoviz/topic.h"

// The average squared vertical distance from the points to the line y = w·x + b, over all the data.
static double mean_squared_error(const double *xs, const double *ys, int n, double w, double b) {
  double total = 0.0;
  for (int i = 0; i < n; i++) {
    const double residual = (w * xs[i] + b) - ys[i];
    total += residual * residual;
  }
  return total / (double)n;
}

// The slope of the mean squared error over the points in `batch` only: an estimate of the full slope.
static void gradient(const double *xs, const double *ys, const int *batch, int size, double w, double b,
                     double *slope_w, double *slope_b) {
  double sum_w = 0.0;
  double sum_b = 0.0;
  for (int k = 0; k < size; k++) {
    const int i = batch[k];
    const double residual = (w * xs[i] + b) - ys[i];
    sum_w += residual * xs[i];
    sum_b += residual;
  }
  const double count = (double)size;
  *slope_w = 2.0 * sum_w / count;
  *slope_b = 2.0 * sum_b / count;
}

// The two ends of y = w·x + b at the left and right edges of the plane, as x, y pairs.
static double *line(const AvPlane *plane, double w, double b) {
  double *out = AV_NEW(double, 4);
  out[0] = av_plane_x_min(plane);
  out[1] = w * av_plane_x_min(plane) + b;
  out[2] = av_plane_x_max(plane);
  out[3] = w * av_plane_x_max(plane) + b;
  return out;
}

// Train both fits for `epochs` passes over the data.
static void train(AvPlane *plane, AvPlot *chart, AvTracer *t, const double *xs, const double *ys, int n, double rate,
                  double decay, int batch_size, int epochs, AvPrng *prng) {
  int *every = AV_NEW(int, n);
  for (int i = 0; i < n; i++) every[i] = i;
  double w = 0.0;  // the minibatch fit
  double b = 0.0;
  double full_w = 0.0;  // the full-batch fit
  double full_b = 0.0;
  av_plane_path(plane, "minibatch fit", line(plane, w, b), 2, false, "tree");
  av_plane_path(plane, "full-batch fit", line(plane, full_w, full_b), 2, false, "active");
  const double start_error = mean_squared_error(xs, ys, n, w, b);
  av_plot_add(chart, "minibatch", 0, start_error);
  av_plot_add(chart, "full batch", 0, start_error);
  int updates = 0;

  int *order = AV_NEW(int, n);
  for (int epoch = 0; epoch < epochs; epoch++) {
    av_set(t, "epoch", av_int(epoch + 1));
    const double step = rate / (1.0 + decay * epoch);  // the learning rate, shrinking each epoch if decay > 0
    av_set(t, "rate", av_real(step));
    // A fresh random order each epoch; consecutive slices of it are the batches.
    memcpy(order, every, sizeof(int) * (size_t)n);
    av_prng_shuffle(prng, order, n);
    for (int first = 0; first < n; first += batch_size) {
      const int *batch = order + first;
      const int size = (first + batch_size < n ? first + batch_size : n) - first;
      av_plane_mark_all(plane, batch, size, "frontier");
      double slope_w, slope_b;
      gradient(xs, ys, batch, size, w, b, &slope_w, &slope_b);
      w -= step * slope_w;
      b -= step * slope_b;
      updates++;
      av_plane_path(plane, "minibatch fit", line(plane, w, b), 2, false, "tree");
      av_plot_add(chart, "minibatch", epoch + (double)(first + size) / n, mean_squared_error(xs, ys, n, w, b));
      av_plane_mark_all(plane, batch, size, "idle");
    }
    av_set(t, "minibatch updates", av_int(updates));

    // Full-batch descent takes one step per pass, on the exact slope.
    double slope_w, slope_b;
    gradient(xs, ys, every, n, full_w, full_b, &slope_w, &slope_b);
    full_w -= step * slope_w;
    full_b -= step * slope_b;
    av_plane_path(plane, "full-batch fit", line(plane, full_w, full_b), 2, false, "active");
    av_plot_add(chart, "full batch", epoch + 1, mean_squared_error(xs, ys, n, full_w, full_b));
  }

  av_set(t, "w", av_real(w));
  av_set(t, "b", av_real(b));
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "data", av_get(input, "plane"));
  const AvJson *points = av_get(input, "points");
  const int n = av_len(points);
  double *xs = AV_NEW(double, n);
  double *ys = AV_NEW(double, n);
  for (int i = 0; i < n; i++) {
    xs[i] = av_at_real(av_at(points, i), 0);
    ys[i] = av_at_real(av_at(points, i), 1);
  }
  for (int i = 0; i < n; i++) av_plane_add(plane, xs[i], ys[i]);
  av_legend(t, "frontier", "In this batch");
  av_legend(t, "tree", "Minibatch fit");
  av_legend(t, "active", "Full-batch fit");
  const char *series[] = {"minibatch", "full batch"};
  AvPlot *chart = av_plot(t, "error", series, 2, "epoch", "mean squared error");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  train(plane, chart, t, xs, ys, n, av_get_real(input, "rate"), av_get_real(input, "decay"),
        (int)av_get_int(input, "batch_size"), (int)av_get_int(input, "epochs"), &prng);
}

ALGOVIZ_TOPIC("optimization/stochastic-gradient-descent", run);

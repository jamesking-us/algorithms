// Linear regression: fit the line y = w·x + b to points by gradient descent on the mean squared error.
#include "algoviz/topic.h"

// The average of the squared vertical distances from the points to the line.
static double mean_squared_error(const double *xs, const double *ys, int n, double w, double b) {
  double total = 0.0;
  for (int i = 0; i < n; i++) {
    const double residual = (w * xs[i] + b) - ys[i];
    total += residual * residual;
  }
  return total / (double)n;
}

// How fast the error grows as w grows, and as b grows.
static void gradient(const double *xs, const double *ys, int count, double w, double b, double *slope_w,
                     double *slope_b) {
  double sum_w = 0.0;
  double sum_b = 0.0;
  for (int i = 0; i < count; i++) {
    const double residual = (w * xs[i] + b) - ys[i];
    sum_w += residual * xs[i];
    sum_b += residual;
  }
  const double n = (double)count;
  *slope_w = 2.0 * sum_w / n;
  *slope_b = 2.0 * sum_b / n;
}

// The least-squares line worked out directly: w = covariance(x, y) / variance(x).
static void closed_form(const double *xs, const double *ys, int count, double *w_out, double *b_out) {
  const double n = (double)count;
  double sum_x = 0.0;
  double sum_y = 0.0;
  for (int i = 0; i < count; i++) {
    sum_x += xs[i];
    sum_y += ys[i];
  }
  const double mean_x = sum_x / n;
  const double mean_y = sum_y / n;
  double lowest = xs[0];
  double highest = xs[0];
  for (int i = 1; i < count; i++) {
    if (xs[i] < lowest) lowest = xs[i];
    if (!(xs[i] < highest)) highest = xs[i];
  }
  if (lowest == highest) {  // every x is the same: no slope can be measured, so take the flat line
    *w_out = 0.0;
    *b_out = mean_y;
    return;
  }
  double covariance = 0.0;
  double variance = 0.0;
  for (int i = 0; i < count; i++) {
    covariance += (xs[i] - mean_x) * (ys[i] - mean_y);
    variance += (xs[i] - mean_x) * (xs[i] - mean_x);
  }
  const double w = covariance / variance;
  *w_out = w;
  *b_out = mean_y - w * mean_x;
}

// The two ends of y = w·x + b at the left and right edges of the plane, as x0, y0, x1, y1.
static const double *line(const AvPlane *plane, double w, double b) {
  double *xy = AV_NEW(double, 4);
  xy[0] = av_plane_x_min(plane);
  xy[1] = w * av_plane_x_min(plane) + b;
  xy[2] = av_plane_x_max(plane);
  xy[3] = w * av_plane_x_max(plane) + b;
  return xy;
}

// Start from a flat line and take `steps` steps downhill on the error. Return w and b.
static void linear_regression(AvPlane *plane, AvPlot *chart, AvTracer *t, const double *xs, const double *ys, int n,
                              double rate, int steps) {
  double w = 0.0;
  double b = 0.0;
  av_plane_path(plane, "fit", line(plane, w, b), 2, false, NULL);
  av_plot_add(chart, "error", 0, mean_squared_error(xs, ys, n, w, b));
  for (int step = 1; step <= steps; step++) {
    double slope_w = 0.0;
    double slope_b = 0.0;
    gradient(xs, ys, n, w, b, &slope_w, &slope_b);
    w -= rate * slope_w;
    b -= rate * slope_b;
    av_plane_path(plane, "fit", line(plane, w, b), 2, false, NULL);
    av_set(t, "w", av_real(w));
    av_set(t, "b", av_real(b));
    av_plot_add(chart, "error", step, mean_squared_error(xs, ys, n, w, b));
  }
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
  for (int i = 0; i < n; i++) {
    av_plane_add(plane, xs[i], ys[i]);
  }
  const char *series[] = {"error"};
  AvPlot *chart = av_plot(t, "error", series, 1, "step", "mean squared error");
  linear_regression(plane, chart, t, xs, ys, n, av_get_real(input, "learning_rate"), (int)av_get_int(input, "steps"));
  if (av_get_bool(input, "compare")) {
    double exact_w = 0.0;
    double exact_b = 0.0;
    closed_form(xs, ys, n, &exact_w, &exact_b);
    av_plane_path(plane, "exact", line(plane, exact_w, exact_b), 2, false, "path");
    av_set(t, "exact w", av_real(exact_w));
    av_set(t, "exact b", av_real(exact_b));
    av_note(t, "The exact line is the least-squares answer worked out directly: compare its w and b with the fit");
  }
}

ALGOVIZ_TOPIC("machine-learning/linear-regression", run);

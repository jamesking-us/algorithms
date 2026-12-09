// Linear regression: fit the line y = w·x + b to points by gradient descent on the mean squared error.
#include <algorithm>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The average of the squared vertical distances from the points to the line.
double mean_squared_error(const std::vector<double>& xs, const std::vector<double>& ys, double w, double b) {
  double total = 0.0;
  for (std::size_t i = 0; i < xs.size(); i++) {
    const double residual = (w * xs[i] + b) - ys[i];
    total += residual * residual;
  }
  return total / static_cast<double>(xs.size());
}

// How fast the error grows as w grows, and as b grows.
std::pair<double, double> gradient(const std::vector<double>& xs, const std::vector<double>& ys, double w, double b) {
  double sum_w = 0.0;
  double sum_b = 0.0;
  for (std::size_t i = 0; i < xs.size(); i++) {
    const double residual = (w * xs[i] + b) - ys[i];
    sum_w += residual * xs[i];
    sum_b += residual;
  }
  const double n = static_cast<double>(xs.size());
  return {2.0 * sum_w / n, 2.0 * sum_b / n};
}

// The least-squares line worked out directly: w = covariance(x, y) / variance(x).
std::pair<double, double> closed_form(const std::vector<double>& xs, const std::vector<double>& ys) {
  const double n = static_cast<double>(xs.size());
  double sum_x = 0.0;
  double sum_y = 0.0;
  for (std::size_t i = 0; i < xs.size(); i++) {
    sum_x += xs[i];
    sum_y += ys[i];
  }
  const double mean_x = sum_x / n;
  const double mean_y = sum_y / n;
  const auto [lowest, highest] = std::minmax_element(xs.begin(), xs.end());
  if (*lowest == *highest) return {0.0, mean_y};  // every x is the same: no slope can be measured, so take the flat line
  double covariance = 0.0;
  double variance = 0.0;
  for (std::size_t i = 0; i < xs.size(); i++) {
    covariance += (xs[i] - mean_x) * (ys[i] - mean_y);
    variance += (xs[i] - mean_x) * (xs[i] - mean_x);
  }
  const double w = covariance / variance;
  return {w, mean_y - w * mean_x};
}

// The two ends of y = w·x + b at the left and right edges of the plane.
std::vector<std::pair<double, double>> line(const TracedPlane& plane, double w, double b) {
  return {{plane.x_min(), w * plane.x_min() + b}, {plane.x_max(), w * plane.x_max() + b}};
}

// Start from a flat line and take `steps` steps downhill on the error. Return w and b.
std::pair<double, double> linear_regression(TracedPlane& plane, TracedPlot& chart, Tracer& t, const std::vector<double>& xs,
                                            const std::vector<double>& ys, double rate, int steps) {
  double w = 0.0;
  double b = 0.0;
  plane.path("fit", line(plane, w, b));
  chart.add("error", 0, mean_squared_error(xs, ys, w, b));
  for (int step = 1; step <= steps; step++) {
    const auto [slope_w, slope_b] = gradient(xs, ys, w, b);
    w -= rate * slope_w;
    b -= rate * slope_b;
    plane.path("fit", line(plane, w, b));
    t.set("w", w);
    t.set("b", b);
    chart.add("error", step, mean_squared_error(xs, ys, w, b));
  }
  return {w, b};
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("data", input["plane"]);
  std::vector<double> xs;
  std::vector<double> ys;
  for (const Json& point : input["points"].as_array()) {
    xs.push_back(point[0].as_double());
    ys.push_back(point[1].as_double());
  }
  for (std::size_t i = 0; i < xs.size(); i++) {
    plane.add(xs[i], ys[i]);
  }
  TracedPlot chart = t.plot("error", {"error"}, "step", "mean squared error");
  linear_regression(plane, chart, t, xs, ys, input["learning_rate"].as_double(), static_cast<int>(input["steps"].as_int()));
  if (input["compare"].as_bool()) {
    const auto [exact_w, exact_b] = closed_form(xs, ys);
    plane.path("exact", line(plane, exact_w, exact_b), false, "path");
    t.set("exact w", exact_w);
    t.set("exact b", exact_b);
    t.note("The exact line is the least-squares answer worked out directly: compare its w and b with the fit");
  }
}

ALGOVIZ_TOPIC("machine-learning/linear-regression", run)

}  // namespace

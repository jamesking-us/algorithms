// Stochastic gradient descent: fit a line by stepping on the slope of a few random points at a time, beside
// full-batch descent.
#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The average squared vertical distance from the points to the line y = w·x + b, over all the data.
double mean_squared_error(const std::vector<double>& xs, const std::vector<double>& ys, double w, double b) {
  double total = 0.0;
  for (std::size_t i = 0; i < xs.size(); i++) {
    const double residual = (w * xs[i] + b) - ys[i];
    total += residual * residual;
  }
  return total / static_cast<double>(xs.size());
}

// The slope of the mean squared error over the points in `batch` only: an estimate of the full slope.
std::pair<double, double> gradient(const std::vector<double>& xs, const std::vector<double>& ys,
                                   const std::vector<int>& batch, double w, double b) {
  double sum_w = 0.0;
  double sum_b = 0.0;
  for (const int i : batch) {
    const double residual = (w * xs[i] + b) - ys[i];
    sum_w += residual * xs[i];
    sum_b += residual;
  }
  const double count = static_cast<double>(batch.size());
  return {2.0 * sum_w / count, 2.0 * sum_b / count};
}

// The two ends of y = w·x + b at the left and right edges of the plane.
std::vector<std::pair<double, double>> line(const TracedPlane& plane, double w, double b) {
  return {{plane.x_min(), w * plane.x_min() + b}, {plane.x_max(), w * plane.x_max() + b}};
}

// Train both fits for `epochs` passes over the data.
void train(TracedPlane& plane, TracedPlot& chart, Tracer& t, const std::vector<double>& xs,
           const std::vector<double>& ys, double rate, double decay, int batch_size, int epochs, Prng& prng) {
  const int n = static_cast<int>(xs.size());
  std::vector<int> every;
  for (int i = 0; i < n; i++) every.push_back(i);
  double w = 0.0;  // the minibatch fit
  double b = 0.0;
  double full_w = 0.0;  // the full-batch fit
  double full_b = 0.0;
  plane.path("minibatch fit", line(plane, w, b), false, "tree");
  plane.path("full-batch fit", line(plane, full_w, full_b), false, "active");
  const double start_error = mean_squared_error(xs, ys, w, b);
  chart.add("minibatch", 0, start_error);
  chart.add("full batch", 0, start_error);
  int updates = 0;

  for (int epoch = 0; epoch < epochs; epoch++) {
    t.set("epoch", epoch + 1);
    const double step = rate / (1.0 + decay * epoch);  // the learning rate, shrinking each epoch if decay > 0
    t.set("rate", step);
    // A fresh random order each epoch; consecutive slices of it are the batches.
    std::vector<int> order = every;
    prng.shuffle(order);
    for (int first = 0; first < n; first += batch_size) {
      const std::vector<int> batch(order.begin() + first, order.begin() + std::min(first + batch_size, n));
      plane.mark_all(batch, "frontier");
      const auto [slope_w, slope_b] = gradient(xs, ys, batch, w, b);
      w -= step * slope_w;
      b -= step * slope_b;
      updates++;
      plane.path("minibatch fit", line(plane, w, b), false, "tree");
      chart.add("minibatch", epoch + static_cast<double>(first + static_cast<int>(batch.size())) / n,
                mean_squared_error(xs, ys, w, b));
      plane.mark_all(batch, "idle");
    }
    t.set("minibatch updates", updates);

    // Full-batch descent takes one step per pass, on the exact slope.
    const auto [slope_w, slope_b] = gradient(xs, ys, every, full_w, full_b);
    full_w -= step * slope_w;
    full_b -= step * slope_b;
    plane.path("full-batch fit", line(plane, full_w, full_b), false, "active");
    chart.add("full batch", epoch + 1, mean_squared_error(xs, ys, full_w, full_b));
  }

  t.set("w", w);
  t.set("b", b);
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("data", input["plane"]);
  std::vector<double> xs;
  std::vector<double> ys;
  for (const Json& point : input["points"].as_array()) {
    xs.push_back(point[0].as_double());
    ys.push_back(point[1].as_double());
  }
  for (std::size_t i = 0; i < xs.size(); i++) plane.add(xs[i], ys[i]);
  t.legend("frontier", "In this batch");
  t.legend("tree", "Minibatch fit");
  t.legend("active", "Full-batch fit");
  TracedPlot chart = t.plot("error", {"minibatch", "full batch"}, "epoch", "mean squared error");
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  train(plane, chart, t, xs, ys, input["rate"].as_double(), input["decay"].as_double(),
        static_cast<int>(input["batch_size"].as_int()), static_cast<int>(input["epochs"].as_int()), prng);
}

ALGOVIZ_TOPIC("optimization/stochastic-gradient-descent", run);

}  // namespace

// Gradient boosting: fit a one-split tree to what the model still gets wrong, add a fraction of it, and repeat.
#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Line = std::vector<std::pair<double, double>>;

// A regression tree with one split: `left` for x below the threshold, `right` from it on.
struct Stump {
  double threshold;
  double left;
  double right;

  double predict(double x) const { return x < threshold ? left : right; }
};

// The stump with the smallest squared error on the targets. Nothing if every x is the same.
//
// Each side predicts the mean of its targets. A threshold is tried halfway between each two
// neighbouring x values; of equally good ones the first wins.
std::optional<Stump> fit_stump(const std::vector<double>& xs, const std::vector<double>& targets) {
  std::vector<double> values = xs;
  std::sort(values.begin(), values.end());
  values.erase(std::unique(values.begin(), values.end()), values.end());
  std::optional<Stump> best;
  double best_error = 0.0;
  for (std::size_t k = 0; k + 1 < values.size(); k++) {
    const double threshold = (values[k] + values[k + 1]) / 2.0;
    double left_sum = 0.0;
    int left_count = 0;
    double right_sum = 0.0;
    int right_count = 0;
    for (std::size_t i = 0; i < xs.size(); i++) {
      if (xs[i] < threshold) {
        left_sum += targets[i];
        left_count++;
      } else {
        right_sum += targets[i];
        right_count++;
      }
    }
    const Stump stump{threshold, left_sum / left_count, right_sum / right_count};
    double error = 0.0;
    for (std::size_t i = 0; i < xs.size(); i++) {
      const double miss = targets[i] - stump.predict(xs[i]);
      error += miss * miss;
    }
    if (!best || error < best_error) {
      best = stump;
      best_error = error;
    }
  }
  return best;
}

// What the boosted model predicts at x: the starting constant plus a fraction of every stump, in order.
double model_value(double base, double rate, const std::vector<Stump>& stumps, double x) {
  double value = base;
  for (const Stump& stump : stumps) value += rate * stump.predict(x);
  return value;
}

// The model as a staircase across the plane: flat between thresholds, a step at each one.
Line model_line(const TracedPlane& plane, double base, double rate, const std::vector<Stump>& stumps) {
  std::vector<double> thresholds;
  for (const Stump& stump : stumps) thresholds.push_back(stump.threshold);
  std::sort(thresholds.begin(), thresholds.end());
  thresholds.erase(std::unique(thresholds.begin(), thresholds.end()), thresholds.end());
  Line line;
  double start = plane.x_min();
  for (double threshold : thresholds) {
    const double value = model_value(base, rate, stumps, start);
    line.emplace_back(start, value);
    line.emplace_back(threshold, value);
    start = threshold;
  }
  const double value = model_value(base, rate, stumps, start);
  line.emplace_back(start, value);
  line.emplace_back(plane.x_max(), value);
  return line;
}

Line stump_line(const TracedPlane& plane, const Stump& stump) {
  return {{plane.x_min(), stump.left}, {stump.threshold, stump.left},
          {stump.threshold, stump.right}, {plane.x_max(), stump.right}};
}

double mean_squared_error(const std::vector<double>& residuals) {
  double total = 0.0;
  for (double r : residuals) total += r * r;
  return total / static_cast<double>(residuals.size());
}

// Boost stumps for squared error. Return the starting constant and the stumps, in the order they were added.
std::pair<double, std::vector<Stump>> gradient_boosting(TracedPlane& data, TracedPlane& errors, TracedPlot& chart,
                                                         Tracer& t, const std::vector<double>& xs,
                                                         const std::vector<double>& ys, double rate, int rounds) {
  // Start from the best constant: the mean.
  double base = 0.0;
  for (double y : ys) base += y;
  base /= static_cast<double>(ys.size());
  std::vector<Stump> stumps;
  data.path("model", model_line(data, base, rate, stumps), false, std::string("path"));

  // For squared error the negative gradient is the residual: what is still left to explain.
  std::vector<double> predictions(xs.size(), base);
  std::vector<double> residuals;
  std::vector<int> points;
  for (std::size_t i = 0; i < xs.size(); i++) {
    residuals.push_back(ys[i] - base);
    points.push_back(errors.add(xs[i], residuals[i]));
  }
  chart.add("error", 0, mean_squared_error(residuals));

  for (int round = 1; round <= rounds; round++) {
    t.set("round", round);
    const std::optional<Stump> stump = fit_stump(xs, residuals);
    if (!stump) {
      t.note("Every point has the same x, so no stump can split them: the mean is already the best model");
      break;
    }
    errors.path("stump", stump_line(errors, *stump), false, std::string("active"));
    t.set("threshold", stump->threshold);
    stumps.push_back(*stump);
    // Add a fraction of the stump to the model; every residual shrinks by that much of the stump.
    for (std::size_t i = 0; i < xs.size(); i++) {
      predictions[i] += rate * stump->predict(xs[i]);
      residuals[i] = ys[i] - predictions[i];
      errors.move(points[i], xs[i], residuals[i]);
    }
    data.path("model", model_line(data, base, rate, stumps), false, std::string("path"));
    chart.add("error", round, mean_squared_error(residuals));
  }
  return {base, stumps};
}

void run(const Json& input, Tracer& t) {
  t.legend("path", "Model");
  t.legend("active", "Stump");
  TracedPlane data = t.plane("data", input["plane"]);
  std::vector<double> xs;
  std::vector<double> ys;
  for (const Json& point : input["points"].as_array()) {
    data.add(point[0].as_double(), point[1].as_double());
    xs.push_back(point[0].as_double());
    ys.push_back(point[1].as_double());
  }
  TracedPlane errors = t.plane("residuals", input["residual_plane"]);
  TracedPlot chart = t.plot("error", {"error"}, "round", "mean squared error");
  const double rate = input["learning_rate"].as_double();
  t.set("learning rate", rate);
  gradient_boosting(data, errors, chart, t, xs, ys, rate, static_cast<int>(input["rounds"].as_int()));
}

ALGOVIZ_TOPIC("machine-learning/gradient-boosting", run)

}  // namespace

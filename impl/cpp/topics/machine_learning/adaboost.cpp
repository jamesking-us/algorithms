// AdaBoost: train one-question classifiers in turn, each on the points the ones before it got wrong, and let them vote.
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const char* const AXES[] = {"x", "y"};

using Line = std::vector<std::pair<double, double>>;

// Predicts `sign` (+1 or -1) where the coordinate on `axis` is below the threshold, and the opposite elsewhere.
struct Stump {
  int axis;
  double threshold;
  int sign;

  int predict(double x, double y) const {
    const double value = axis == 0 ? x : y;
    return value < threshold ? sign : -sign;
  }
};

// The number to two decimal places without trailing zeros, written the same way in every language.
std::string decimal(double value) {
  const long long hundredths = static_cast<long long>(std::floor(std::fabs(value) * 100.0 + 0.5));
  std::string text = std::to_string(hundredths / 100);
  if (hundredths % 100 != 0) {
    text += "." + std::to_string(hundredths % 100 / 10);
    if (hundredths % 10 != 0) text += std::to_string(hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? "-" + text : text;
}

// The stump as a rule, such as "x < 3.5 is +".
std::string describe(const Stump& stump) {
  return std::string(AXES[stump.axis]) + " < " + decimal(stump.threshold) + " is " + (stump.sign > 0 ? "+" : "-");
}

// The stump with the smallest weighted error, and that error. Nothing if every point is in the same place.
//
// Thresholds lie halfway between neighbouring values on each axis; each is tried both ways
// round. Of equally good stumps the first one tried wins.
std::pair<std::optional<Stump>, double> best_stump(const std::vector<double>& xs, const std::vector<double>& ys,
                                                   const std::vector<int>& labels, const std::vector<double>& weights) {
  std::optional<Stump> best;
  double best_error = 0.0;
  for (int axis = 0; axis < 2; axis++) {
    std::vector<double> values = axis == 0 ? xs : ys;
    std::sort(values.begin(), values.end());
    values.erase(std::unique(values.begin(), values.end()), values.end());
    for (std::size_t k = 0; k + 1 < values.size(); k++) {
      const double threshold = (values[k] + values[k + 1]) / 2.0;
      for (int sign : {1, -1}) {
        const Stump stump{axis, threshold, sign};
        double error = 0.0;
        for (std::size_t i = 0; i < xs.size(); i++) {
          if (stump.predict(xs[i], ys[i]) != labels[i]) error += weights[i];
        }
        if (!best || error < best_error) {
          best = stump;
          best_error = error;
        }
      }
    }
  }
  return {best, best_error};
}

// The weighted vote at a position: positive means class +, negative class -.
double score(const std::vector<Stump>& stumps, const std::vector<double>& alphas, double x, double y) {
  double total = 0.0;
  for (std::size_t k = 0; k < stumps.size(); k++) total += alphas[k] * stumps[k].predict(x, y);
  return total;
}

Line boundary(const TracedPlane& plane, const Stump& stump) {
  if (stump.axis == 0) return {{stump.threshold, plane.y_min()}, {stump.threshold, plane.y_max()}};
  return {{plane.x_min(), stump.threshold}, {plane.x_max(), stump.threshold}};
}

struct Ensemble {
  std::vector<Stump> stumps;
  std::vector<double> alphas;
};

// Boost stumps for up to `rounds` rounds. Return the stumps and their votes.
Ensemble adaboost(TracedPlane& plane, TracedGrid& table, TracedPlot& chart, Tracer& t, const std::vector<int>& points,
                  const std::vector<int>& labels, int rounds) {
  const int n = static_cast<int>(points.size());
  std::vector<double> xs;
  std::vector<double> ys;
  for (int p : points) {
    xs.push_back(plane.x(p));
    ys.push_back(plane.y(p));
  }
  std::vector<double> weights(points.size(), 1.0 / n);
  for (int i = 0; i < n; i++) table.set_real(0, i, weights[i]);
  Ensemble ensemble;
  for (int round = 1; round <= rounds; round++) {
    t.set("round", round);
    const auto [found, error] = best_stump(xs, ys, labels, weights);
    if (!found) {
      t.note("Every point is in the same place, so no stump can split them");
      break;
    }
    const Stump stump = *found;
    t.set("weighted error", error);
    if (error >= 0.5) {
      t.note("No stump does better than a coin toss on these weights, so boosting stops");
      break;
    }
    // The stump's say in the vote: large when its weighted error is small.
    const double alpha = 0.5 * fmath::log((1.0 - error) / std::max(error, 1e-10));
    t.set("alpha", alpha);
    ensemble.stumps.push_back(stump);
    ensemble.alphas.push_back(alpha);
    plane.path("round " + std::to_string(round) + ": " + describe(stump), boundary(plane, stump));

    // Reweight: mistakes are multiplied by e^alpha, hits by e^-alpha, then all are scaled to sum to one.
    std::vector<int> wrong;
    std::vector<int> right;
    double total = 0.0;
    for (int i = 0; i < n; i++) {
      const int vote = stump.predict(xs[i], ys[i]);
      if (vote != labels[i]) {
        wrong.push_back(points[i]);
      } else {
        right.push_back(points[i]);
      }
      weights[i] *= fmath::exp(-alpha * labels[i] * vote);
      total += weights[i];
    }
    for (int i = 0; i < n; i++) {
      weights[i] /= total;
      table.set_real(0, i, weights[i]);
    }
    plane.mark_all(right, "idle");
    plane.mark_all(wrong, "target");

    plane.set_field(21, 21, [&ensemble](double x, double y) { return score(ensemble.stumps, ensemble.alphas, x, y); });
    int mistakes = 0;
    for (int i = 0; i < n; i++) {
      if ((score(ensemble.stumps, ensemble.alphas, xs[i], ys[i]) > 0.0 ? 1 : -1) != labels[i]) mistakes++;
    }
    chart.add("weighted error", round, error);
    chart.add("vote's error", round, static_cast<double>(mistakes) / n);
    if (error == 0.0) {
      t.note("This stump alone classifies every point correctly, so there is nothing left to boost");
      break;
    }
  }
  return ensemble;
}

void run(const Json& input, Tracer& t) {
  t.legend("target", "Misclassified");
  TracedPlane plane = t.plane("data", input["plane"]);
  std::vector<int> points;
  std::vector<int> labels;
  for (const Json& item : input["points"].as_array()) {
    const int label = static_cast<int>(item[2].as_int());
    const int point = plane.add(item[0].as_double(), item[1].as_double(), std::to_string(points.size() + 1));
    plane.group(point, label);
    points.push_back(point);
    labels.push_back(label == 1 ? 1 : -1);
  }
  std::vector<std::string> names;
  for (std::size_t i = 0; i < points.size(); i++) names.push_back(std::to_string(i + 1));
  TracedGrid table = t.table("weights", {"weight"}, names);
  TracedPlot chart = t.plot("error", {"weighted error", "vote's error"}, "round", "error");
  const Ensemble ensemble = adaboost(plane, table, chart, t, points, labels, static_cast<int>(input["rounds"].as_int()));

  // The final classifier is the weighted vote; show which points it still gets wrong.
  std::vector<int> wrong;
  for (std::size_t i = 0; i < points.size(); i++) {
    const double vote = score(ensemble.stumps, ensemble.alphas, plane.x(points[i]), plane.y(points[i]));
    if ((vote > 0.0 ? 1 : -1) != labels[i]) wrong.push_back(points[i]);
  }
  plane.mark_all(points, "idle");
  plane.mark_all(wrong, "target");
  t.set("vote's mistakes", static_cast<int>(wrong.size()));
}

ALGOVIZ_TOPIC("machine-learning/adaboost", run)

}  // namespace

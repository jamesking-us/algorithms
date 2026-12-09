// Softmax regression: one linear score per class, turned into probabilities, trained by gradient descent on cross-entropy.
#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The colour of group k on the plane is the colour of state COLOURS[k], so a region can match its points.
const char* const COLOURS[] = {"tree", "active", "done", "pivot"};

using Weights = std::vector<std::array<double, 3>>;  // w_x, w_y, b for each class
using Polygon = std::vector<std::pair<double, double>>;

// Each class's score w_x·x + w_y·y + b at a position.
std::vector<double> scores(const Weights& weights, double x, double y) {
  std::vector<double> z;
  for (const auto& w : weights) z.push_back(w[0] * x + w[1] * y + w[2]);
  return z;
}

// The softmax of the scores, shifted by the largest score so that no exponential overflows.
std::vector<double> probabilities(const Weights& weights, double x, double y) {
  const std::vector<double> z = scores(weights, x, y);
  const double top = *std::max_element(z.begin(), z.end());
  std::vector<double> p;
  for (double score : z) p.push_back(fmath::exp(score - top));
  double total = 0.0;
  for (double value : p) total += value;
  for (double& value : p) value /= total;
  return p;
}

// The average of -log(probability given to the right class).
double cross_entropy(const Weights& weights, const std::vector<double>& xs, const std::vector<double>& ys,
                     const std::vector<int>& labels) {
  double total = 0.0;
  for (std::size_t i = 0; i < xs.size(); i++) {
    const std::vector<double> z = scores(weights, xs[i], ys[i]);
    const double top = *std::max_element(z.begin(), z.end());
    double spread = 0.0;
    for (double score : z) spread += fmath::exp(score - top);
    // -log softmax, written as log-sum-exp minus the right score, so that it never asks for log(0).
    total += top + fmath::log(spread) - z[labels[i]];
  }
  return total / static_cast<double>(xs.size());
}

// The class with the highest score; the earliest of several equal.
int predict(const Weights& weights, double x, double y) {
  const std::vector<double> z = scores(weights, x, y);
  int best = 0;
  for (int k = 1; k < static_cast<int>(z.size()); k++) {
    if (z[k] > z[best]) best = k;
  }
  return best;
}

// The part of a convex polygon where a·x + b·y + c >= 0 (one step of Sutherland-Hodgman).
Polygon clip(const Polygon& polygon, double a, double b, double c) {
  Polygon kept;
  for (std::size_t k = 0; k < polygon.size(); k++) {
    const auto [px, py] = polygon[k];
    const auto [qx, qy] = polygon[(k + 1) % polygon.size()];
    const double p_side = a * px + b * py + c;
    const double q_side = a * qx + b * qy + c;
    if (p_side >= 0.0) kept.emplace_back(px, py);
    if ((p_side >= 0.0) != (q_side >= 0.0)) {
      const double share = p_side / (p_side - q_side);
      kept.emplace_back(px + share * (qx - px), py + share * (qy - py));
    }
  }
  return kept;
}

// Where class k scores at least as high as every other class: the plane cut by one line per rival.
Polygon region(const TracedPlane& plane, const Weights& weights, int k) {
  Polygon polygon = {{plane.x_min(), plane.y_min()}, {plane.x_max(), plane.y_min()},
                     {plane.x_max(), plane.y_max()}, {plane.x_min(), plane.y_max()}};
  for (int j = 0; j < static_cast<int>(weights.size()); j++) {
    if (j != k && !polygon.empty()) {
      polygon = clip(polygon, weights[k][0] - weights[j][0], weights[k][1] - weights[j][1],
                     weights[k][2] - weights[j][2]);
    }
  }
  return polygon.size() >= 3 ? polygon : Polygon{};
}

// Start with every score zero and take one step downhill per epoch. Return the weights, one row per class.
Weights softmax_regression(TracedPlane& plane, TracedGrid& table, TracedPlot& chart, Tracer& t,
                           const std::vector<double>& xs, const std::vector<double>& ys, const std::vector<int>& labels,
                           int classes, double rate, int epochs, int every) {
  const double n = static_cast<double>(xs.size());
  Weights weights(static_cast<std::size_t>(classes), {0.0, 0.0, 0.0});
  for (int epoch = 1; epoch <= epochs; epoch++) {
    chart.add("loss", epoch - 1, cross_entropy(weights, xs, ys, labels));
    // The slope for class k: each point pulls by (probability of k) - (1 if k is its class else 0).
    Weights slopes(static_cast<std::size_t>(classes), {0.0, 0.0, 0.0});
    for (std::size_t i = 0; i < xs.size(); i++) {
      const std::vector<double> p = probabilities(weights, xs[i], ys[i]);
      for (int k = 0; k < classes; k++) {
        const double error = p[k] - (labels[i] == k ? 1.0 : 0.0);
        slopes[k][0] += error * xs[i];
        slopes[k][1] += error * ys[i];
        slopes[k][2] += error;
      }
    }
    for (int k = 0; k < classes; k++) {
      for (int m = 0; m < 3; m++) weights[k][m] -= rate * slopes[k][m] / n;
    }

    if (epoch % every == 0 || epoch == epochs) {
      t.set("epoch", epoch);
      for (int k = 0; k < classes; k++) {
        for (int m = 0; m < 3; m++) table.set_real(k, m, weights[k][m]);
        plane.path("class " + std::to_string(k + 1), region(plane, weights, k), true, std::string(COLOURS[k]));
      }
      int wrong = 0;
      for (std::size_t i = 0; i < xs.size(); i++) {
        if (predict(weights, xs[i], ys[i]) != labels[i]) wrong++;
      }
      t.set("mistakes", wrong);
    }
  }
  chart.add("loss", epochs, cross_entropy(weights, xs, ys, labels));
  return weights;
}

void run(const Json& input, Tracer& t) {
  int classes = 0;
  for (const Json& item : input["points"].as_array()) classes = std::max(classes, static_cast<int>(item[2].as_int()) + 1);
  for (int k = 0; k < classes; k++) t.legend(COLOURS[k], "Class " + std::to_string(k + 1));
  TracedPlane plane = t.plane("data", input["plane"]);
  std::vector<double> xs;
  std::vector<double> ys;
  std::vector<int> labels;
  for (const Json& item : input["points"].as_array()) {
    const int label = static_cast<int>(item[2].as_int());
    const int point = plane.add(item[0].as_double(), item[1].as_double());
    plane.group(point, label);
    xs.push_back(item[0].as_double());
    ys.push_back(item[1].as_double());
    labels.push_back(label);
  }
  std::vector<std::string> names;
  for (int k = 0; k < classes; k++) names.push_back("class " + std::to_string(k + 1));
  TracedGrid table = t.table("weights", names, {"w_x", "w_y", "b"});
  TracedPlot chart = t.plot("loss", {"loss"}, "epoch", "cross-entropy");
  softmax_regression(plane, table, chart, t, xs, ys, labels, classes, input["learning_rate"].as_double(),
                     static_cast<int>(input["epochs"].as_int()), static_cast<int>(input["every"].as_int()));
}

ALGOVIZ_TOPIC("machine-learning/softmax-regression", run)

}  // namespace

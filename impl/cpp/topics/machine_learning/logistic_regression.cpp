// Logistic regression: learn a line between two classes, and how sure to be, by gradient descent on log loss.
#include <cmath>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

struct Weights {
  double w1, w2, b;
};

// The average of -log(probability the model gave to the right class).
double log_loss(const std::vector<double>& xs, const std::vector<double>& ys, const std::vector<int>& labels,
                double w1, double w2, double b) {
  double total = 0.0;
  for (std::size_t i = 0; i < xs.size(); i++) {
    const double z = w1 * xs[i] + w2 * ys[i] + b;
    const double margin = labels[i] == 1 ? z : -z;
    // -log(sigmoid(margin)), written so that a confident wrong answer cannot ask for log(0).
    total += fmath::log(1.0 + fmath::exp(-margin));
  }
  return total / static_cast<double>(xs.size());
}

// How many points are on the wrong side of the line where the probability is one half.
int mistakes(const std::vector<double>& xs, const std::vector<double>& ys, const std::vector<int>& labels,
             double w1, double w2, double b) {
  int wrong = 0;
  for (std::size_t i = 0; i < xs.size(); i++) {
    const int predicted = w1 * xs[i] + w2 * ys[i] + b > 0.0 ? 1 : 0;
    if (predicted != labels[i]) wrong++;
  }
  return wrong;
}

// Two points on the line w1·x + w2·y + b = 0, on opposite edges of the plane. None if there is no line.
std::vector<std::pair<double, double>> boundary(const TracedPlane& plane, double w1, double w2, double b) {
  if (w1 == 0.0 && w2 == 0.0) return {};
  if (std::fabs(w2) >= std::fabs(w1)) {  // closer to horizontal: one end on the left edge, one on the right
    return {
        {plane.x_min(), -(w1 * plane.x_min() + b) / w2},
        {plane.x_max(), -(w1 * plane.x_max() + b) / w2},
    };
  }
  return {
      {-(w2 * plane.y_min() + b) / w1, plane.y_min()},
      {-(w2 * plane.y_max() + b) / w1, plane.y_max()},
  };
}

// Start with no line and take one step downhill on the loss per epoch. Return w1, w2 and b.
Weights logistic_regression(TracedPlane& plane, TracedPlot& chart, Tracer& t, const std::vector<double>& xs,
                            const std::vector<double>& ys, const std::vector<int>& labels, double rate, int epochs) {
  const double n = static_cast<double>(xs.size());
  double w1 = 0.0;
  double w2 = 0.0;
  double b = 0.0;
  int wrong = mistakes(xs, ys, labels, w1, w2, b);
  t.set("mistakes", wrong);
  chart.add("loss", 0, log_loss(xs, ys, labels, w1, w2, b));
  for (int epoch = 1; epoch <= epochs; epoch++) {
    // The slope of the loss: each point pulls in proportion to how wrong its probability is.
    double slope1 = 0.0;
    double slope2 = 0.0;
    double slope_b = 0.0;
    for (std::size_t i = 0; i < xs.size(); i++) {
      const double error = fmath::sigmoid(w1 * xs[i] + w2 * ys[i] + b) - labels[i];
      slope1 += error * xs[i];
      slope2 += error * ys[i];
      slope_b += error;
    }
    w1 -= rate * slope1 / n;
    w2 -= rate * slope2 / n;
    b -= rate * slope_b / n;
    plane.path("boundary", boundary(plane, w1, w2, b));
    const int still_wrong = mistakes(xs, ys, labels, w1, w2, b);
    if (still_wrong != wrong) {
      wrong = still_wrong;
      t.set("mistakes", wrong);
    }
    chart.add("loss", epoch, log_loss(xs, ys, labels, w1, w2, b));
  }
  return {w1, w2, b};
}

void run(const Json& input, Tracer& t) {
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
  TracedPlot chart = t.plot("loss", {"loss"}, "epoch", "log loss");
  logistic_regression(plane, chart, t, xs, ys, labels, input["learning_rate"].as_double(),
                      static_cast<int>(input["epochs"].as_int()));
}

ALGOVIZ_TOPIC("machine-learning/logistic-regression", run)

}  // namespace

// Perceptron: learn a straight line that separates two classes by correcting one mistake at a time.
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

struct Weights {
  double w1, w2, b;
  bool converged;
};

// Class 1 on the positive side of the line w1·x + w2·y + b = 0, class 0 otherwise.
int predict(double w1, double w2, double b, double x, double y) {
  return w1 * x + w2 * y + b > 0.0 ? 1 : 0;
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

// Return the weights w1, w2, b and whether an epoch passed without a mistake.
Weights perceptron(TracedPlane& plane, TracedPlot& chart, Tracer& t, const std::vector<int>& points,
                   const std::vector<int>& labels, int max_epochs) {
  double w1 = 0.0;
  double w2 = 0.0;
  double b = 0.0;
  for (int epoch = 1; epoch <= max_epochs; epoch++) {
    t.set("epoch", epoch);
    int mistakes = 0;
    for (std::size_t i = 0; i < points.size(); i++) {
      plane.probe(points[i]);
      const double x = plane.x(points[i]);
      const double y = plane.y(points[i]);
      const int error = labels[i] - predict(w1, w2, b, x, y);
      if (error != 0) {
        // The update rule: add the point to the weights if it should be on the
        // positive side, subtract it if it should be on the other.
        mistakes++;
        plane.mark(points[i], "active");
        w1 += error * x;
        w2 += error * y;
        b += error;
        plane.path("boundary", boundary(plane, w1, w2, b));
        plane.mark(points[i], "idle");
      }
    }
    chart.add("mistakes", epoch, mistakes);
    if (mistakes == 0) {
      plane.path("boundary", boundary(plane, w1, w2, b), false, "path");
      return {w1, w2, b, true};
    }
  }
  t.note("Stopped at the limit of " + std::to_string(max_epochs) + " epochs: the last one still made mistakes");
  return {w1, w2, b, false};
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("data", input["plane"]);
  std::vector<int> points;
  std::vector<int> labels;
  for (const Json& item : input["points"].as_array()) {
    const int label = static_cast<int>(item[2].as_int());
    const int point = plane.add(item[0].as_double(), item[1].as_double());
    plane.group(point, label);
    points.push_back(point);
    labels.push_back(label);
  }
  TracedPlot chart = t.plot("mistakes", {"mistakes"}, "epoch", "mistakes");
  perceptron(plane, chart, t, points, labels, static_cast<int>(input["max_epochs"].as_int()));
}

ALGOVIZ_TOPIC("machine-learning/perceptron", run)

}  // namespace

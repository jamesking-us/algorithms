// Lagrange interpolation: the one polynomial of lowest degree through a set of points, built as a sum of basis polynomials.
//
// The basis polynomial L_i is 1 at the i-th point's x and 0 at every other point's x. Scaled by y_i, it
// passes through point i and vanishes at the others, so adding the scaled basis polynomials of all the
// points gives a curve through every one of them.
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Line = std::vector<std::pair<double, double>>;

// L_i(x): the product over every other node j of (x − x_j) / (x_i − x_j).
double basis(const std::vector<double>& xs, int i, double x) {
  double product = 1.0;
  for (int j = 0; j < static_cast<int>(xs.size()); j++) {
    if (j != i) {
      product *= (x - xs[j]) / (xs[i] - xs[j]);
    }
  }
  return product;
}

// Return the interpolating polynomial at each sample x, drawing it as the terms y_i · L_i are added.
std::vector<double> interpolate(const std::vector<double>& xs, const std::vector<double>& ys,
                                const std::vector<double>& samples, TracedPlane& plane, const std::vector<int>& nodes) {
  std::vector<double> total(samples.size(), 0.0);
  for (int i = 0; i < static_cast<int>(xs.size()); i++) {
    plane.mark(nodes[i], "active");
    Line term;
    for (std::size_t k = 0; k < samples.size(); k++) {
      const double height = ys[i] * basis(xs, i, samples[k]);
      term.push_back({samples[k], height});
      total[k] += height;
    }
    plane.path("newest term", term, false, "frontier");
    Line sum;
    for (std::size_t k = 0; k < samples.size(); k++) {
      sum.push_back({samples[k], total[k]});
    }
    plane.path("interpolant", sum, false, "path");
    plane.mark(nodes[i], "done");
  }
  plane.path("newest term", {});
  return total;
}

// Runge's function 1 / (1 + 25x²): smooth, yet hard to interpolate at equally spaced points.
double runge(double x) { return 1.0 / (1.0 + 25.0 * x * x); }

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "The newest term");
  t.legend("path", "Interpolant");
  TracedPlane plane = t.plane("plane", input["plane"]);
  std::vector<double> xs;
  std::vector<double> ys;
  const bool given = input.contains("points");
  if (given) {
    for (const Json& point : input["points"].as_array()) {
      xs.push_back(point[0].as_double());
      ys.push_back(point[1].as_double());
    }
  } else {
    // Samples of Runge's function at n nodes on [-1, 1], equally spaced or at Chebyshev points.
    const int n = static_cast<int>(input["nodes"].as_int());
    for (int k = 0; k < n; k++) {
      double x;
      if (input["spacing"].as_string() == "chebyshev") {
        x = -fmath::cos((2 * k + 1) * fmath::PI / (2 * n));  // crowded towards the ends
      } else {
        x = -1.0 + 2.0 * k / (n - 1);
      }
      xs.push_back(x);
      ys.push_back(runge(x));
    }
  }
  const int count = 80;
  std::vector<double> samples;
  for (int k = 0; k <= count; k++) {
    samples.push_back(plane.x_min() + (plane.x_max() - plane.x_min()) * k / count);
  }
  if (!given) {
    Line function;
    for (const double x : samples) {
      function.push_back({x, runge(x)});
    }
    plane.path("Runge's function", function);
  }
  std::vector<int> nodes;
  for (int i = 0; i < static_cast<int>(xs.size()); i++) {
    nodes.push_back(plane.add(xs[i], ys[i], "P" + std::to_string(i)));
  }
  const std::vector<double> curve = interpolate(xs, ys, samples, plane, nodes);
  t.set("degree", static_cast<int>(xs.size()) - 1);
  if (!given) {
    double worst = 0.0;  // how far the interpolant strays from the function between -1 and 1
    for (std::size_t k = 0; k < samples.size(); k++) {
      if (-1.0 <= samples[k] && samples[k] <= 1.0) {
        worst = std::max(worst, std::fabs(curve[k] - runge(samples[k])));
      }
    }
    t.set("largest error", worst);
  }
}

ALGOVIZ_TOPIC("mathematics/lagrange-interpolation", run)

}  // namespace

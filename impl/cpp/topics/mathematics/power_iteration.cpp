// Power iteration: multiply a vector by a matrix again and again, rescaling it to length 1, and it turns towards
// the direction the matrix stretches most: the eigenvector of the eigenvalue largest in size.
//
// Write the start as a mix of eigenvectors. Each multiplication scales every part by its eigenvalue, so
// after k steps the part along the dominant eigenvector has grown by its eigenvalue to the power k, more
// than any other. The Rayleigh quotient v · Av of the unit vector v then estimates that eigenvalue.
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return the dominant eigenvalue of the 2×2 matrix, or nothing if the vector has not settled after max_steps.
//
// The vector has settled when a step turns it by less than tolerance (allowing it to flip, which a
// negative eigenvalue does at every step).
std::optional<double> power_iteration(TracedGrid& matrix, double vx, double vy, double tolerance, int max_steps,
                                      TracedPlane& plane, TracedPlot& chart, Tracer& t) {
  const double a = matrix.get_real(0, 0);
  const double b = matrix.get_real(0, 1);
  const double c = matrix.get_real(1, 0);
  const double d = matrix.get_real(1, 1);
  double length = std::sqrt(vx * vx + vy * vy);
  vx /= length;
  vy /= length;
  int point = plane.add(vx, vy, "v0");
  plane.path("vector v", {{0.0, 0.0}, {vx, vy}}, false, "active");
  for (int step = 1; step <= max_steps; step++) {
    double wx = a * vx + b * vy;
    double wy = c * vx + d * vy;
    plane.path("image A v", {{0.0, 0.0}, {wx, wy}}, false, "frontier");
    const double rayleigh = vx * wx + vy * wy;  // v · Av, with v of length 1
    chart.add("Rayleigh quotient", step, rayleigh);
    t.set("Rayleigh quotient", rayleigh);
    length = std::sqrt(wx * wx + wy * wy);
    if (length == 0.0) {
      t.note("A v is zero: v lies along an eigenvector whose eigenvalue is 0, and there is nothing to rescale");
      return std::nullopt;
    }
    wx /= length;
    wy /= length;
    // How far v turned: the smaller of |w − v|² and |w + v|², so that a flip to −v counts as no turn.
    const double minus = (wx - vx) * (wx - vx) + (wy - vy) * (wy - vy);
    const double plus = (wx + vx) * (wx + vx) + (wy + vy) * (wy + vy);
    const double turned = std::min(minus, plus);
    vx = wx;
    vy = wy;
    plane.mark(point, "visited");
    point = plane.add(vx, vy, "v" + std::to_string(step));
    plane.path("vector v", {{0.0, 0.0}, {vx, vy}}, false, "active");
    if (turned <= tolerance * tolerance) {
      plane.path("image A v", {});
      plane.mark(point, "path");
      return rayleigh;
    }
  }
  t.note("After " + std::to_string(max_steps) + " steps v is still turning: no single direction has taken over");
  return std::nullopt;
}

// Points around the circle of radius 1, where every rescaled vector ends.
std::vector<std::pair<double, double>> unit_circle(int segments) {
  std::vector<std::pair<double, double>> circle;
  for (int k = 0; k < segments; k++) {
    const double angle = 2.0 * fmath::PI * k / segments;
    circle.push_back({fmath::cos(angle), fmath::sin(angle)});
  }
  return circle;
}

void run(const Json& input, Tracer& t) {
  t.legend("active", "Vector v");
  t.legend("frontier", "Image A v");
  TracedPlane plane = t.plane("vectors", input["plane"]);
  plane.path("unit circle", unit_circle(48), true);
  TracedGrid matrix = t.grid("A", Json(Json::Object{{"values", input["matrix"]},
                                                   {"row_labels", Json(Json::Array{"1", "2"})},
                                                   {"col_labels", Json(Json::Array{"1", "2"})}}));
  TracedPlot chart = t.plot("estimates", {"Rayleigh quotient", "dominant eigenvalue"}, "step", "estimate");
  const int max_steps = static_cast<int>(input["max_steps"].as_int());
  if (input.contains("eigenvalue")) {  // the answer, when known, drawn as a level line to compare against
    chart.add("dominant eigenvalue", 1, input["eigenvalue"].as_double());
    chart.add("dominant eigenvalue", max_steps, input["eigenvalue"].as_double());
  }
  const Json& start = input["start"];
  power_iteration(matrix, start[0].as_double(), start[1].as_double(), input["tolerance"].as_double(), max_steps,
                  plane, chart, t);
}

ALGOVIZ_TOPIC("mathematics/power-iteration", run)

}  // namespace

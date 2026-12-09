// De Casteljau's algorithm: a point of a Bezier curve by repeated linear interpolation.
//
// For a parameter t between 0 and 1, replace each pair of neighbouring control points by the
// point a fraction t of the way from the first to the second. That leaves one point fewer. Do it
// again with the new points, and again, until one point is left: it is the curve's point at t.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The colour of each level of the construction.
const char* const LEVELS[5] = {"frontier", "active", "pivot", "visited", "target"};
// The name of each level's points: Q0, Q1, ... then R0, R1, ...; the last point is B.
const std::string LETTERS = "QRSTUVWXYZ";

using Positions = std::vector<std::pair<double, double>>;

// The number a fraction t of the way from a to b.
double lerp(double a, double b, double t) { return (1 - t) * a + t * b; }

// The curve's point at t, drawing the construction: each level of interpolated points and the lines through them.
std::pair<double, double> de_casteljau(TracedPlane& plane, double t_value, const std::vector<int>& control) {
  std::vector<int> level = control;
  std::vector<int> made;
  int depth = 0;
  while (level.size() > 1) {
    depth++;
    std::vector<int> below;
    for (std::size_t i = 0; i + 1 < level.size(); i++) {
      plane.pair(level[i], level[i + 1]);
      const double x = lerp(plane.x(level[i]), plane.x(level[i + 1]), t_value);
      const double y = lerp(plane.y(level[i]), plane.y(level[i + 1]), t_value);
      if (level.size() == 2) {
        below.push_back(plane.add(x, y, "B", "diamond"));
      } else {
        const char letter = LETTERS[static_cast<std::size_t>(depth - 1) % LETTERS.size()];
        below.push_back(plane.add(x, y, std::string(1, letter) + std::to_string(i)));
      }
    }
    made.insert(made.end(), below.begin(), below.end());
    if (below.size() > 1) {
      const char* state = LEVELS[(depth - 1) % 5];
      plane.mark_all(below, state);
      Positions line;
      for (int p : below) line.emplace_back(plane.x(p), plane.y(p));
      plane.path("level " + std::to_string(depth), line, false, state);
    }
    level = below;
  }
  const int point = level[0];
  plane.mark(point, "path");
  const double x = plane.x(point);
  const double y = plane.y(point);
  // Clear the construction away before the next t.
  plane.remove_all(made);
  for (int d = 1; d < depth; d++) {
    plane.path("level " + std::to_string(d), {});
  }
  return {x, y};
}

// The curve at t = 0, 1/steps, 2/steps, ..., 1.
Positions trace_curve(TracedPlane& plane, Tracer& t, const std::vector<int>& control, int steps) {
  Positions curve;
  for (int k = 0; k <= steps; k++) {
    const double t_value = static_cast<double>(k) / steps;
    t.set("t", t_value);
    const auto [x, y] = de_casteljau(plane, t_value, control);
    curve.emplace_back(x, y);
    if (k == 0) {
      plane.path("curve", curve, false, "done");
    } else {
      plane.extend("curve", x, y);
    }
  }
  return curve;
}

void run(const Json& input, Tracer& t) {
  t.legend("tree", "Control polygon");
  t.legend("frontier", "Level 1");
  t.legend("active", "Level 2");
  t.legend("pivot", "Level 3");
  t.legend("visited", "Level 4");
  t.legend("path", "Point on the curve");
  t.legend("done", "Curve");
  TracedPlane plane = t.plane("plane", input["plane"]);
  std::vector<int> control;
  Positions polygon;
  for (const Json& point : input["points"].as_array()) {
    const std::string label = "P" + std::to_string(control.size());
    control.push_back(plane.add(point[0].as_double(), point[1].as_double(), label));
    polygon.emplace_back(plane.x(control.back()), plane.y(control.back()));
  }
  plane.path("control polygon", polygon, false, "tree");
  trace_curve(plane, t, control, static_cast<int>(input["steps"].as_int()));
}

ALGOVIZ_TOPIC("geometry/de-casteljau", run)

}  // namespace

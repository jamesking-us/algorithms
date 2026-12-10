// Catmull-Rom spline: a smooth curve through every control point, built one segment at a time.
//
// The segment from P[i] to P[i+1] is a cubic that leaves P[i] along a tangent taken from its
// neighbours P[i-1] and P[i+1], and arrives at P[i+1] along a tangent taken from P[i] and P[i+2].
// How far apart the points are counted to be (the knot spacing, |P[i+1] - P[i]| to the power
// alpha) decides how much the curve overshoots: alpha 0 is uniform, 1/2 centripetal, 1 chordal.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The colour of the curve drawn for each alpha in turn.
const char* const STATES[3] = {"done", "path", "target"};

using Positions = std::vector<std::pair<double, double>>;

// The usual names of the three common choices of alpha.
std::string name(double alpha) {
  if (alpha == 0.0) return "uniform";
  if (alpha == 0.5) return "centripetal";
  if (alpha == 1.0) return "chordal";
  return "other";
}

// |b - a| to the power alpha, as exp(alpha * log(|b - a|^2) / 2). Equal points count as 1 apart.
double knot_gap(double ax, double ay, double bx, double by, double alpha) {
  const double dx = bx - ax;
  const double dy = by - ay;
  const double d2 = dx * dx + dy * dy;
  if (d2 == 0.0) return 1.0;
  return fmath::exp(alpha * fmath::log(d2) / 2.0);
}

// The tangent at point i, scaled to a segment whose knot gap is `span`. It blends the chord into i
// and the chord out of i, each divided by its knot gap. With equal gaps it is (P[i+1] - P[i-1]) / 2.
std::pair<double, double> tangent(const std::vector<double>& xs, const std::vector<double>& ys,
                                  const std::vector<double>& gaps, int i, double span) {
  const auto k = static_cast<std::size_t>(i);
  const double g0 = gaps[k - 1];  // from i-1 to i
  const double g1 = gaps[k];      // from i to i+1
  const double tx = (xs[k] - xs[k - 1]) / g0 - (xs[k + 1] - xs[k - 1]) / (g0 + g1) + (xs[k + 1] - xs[k]) / g1;
  const double ty = (ys[k] - ys[k - 1]) / g0 - (ys[k + 1] - ys[k - 1]) / (g0 + g1) + (ys[k + 1] - ys[k]) / g1;
  return {tx * span, ty * span};  // per unit of the segment's own parameter, which runs from 0 to 1
}

// The cubic that starts at p with slope m and ends at q with slope n, at s between 0 and 1.
double hermite(double p, double m, double q, double n, double s) {
  const double s2 = s * s;
  const double s3 = s2 * s;
  return (2.0 * s3 - 3.0 * s2 + 1.0) * p + (s3 - 2.0 * s2 + s) * m + (-2.0 * s3 + 3.0 * s2) * q + (s3 - s2) * n;
}

// The control points steering segment `seg`: its two ends and their outer neighbours.
std::vector<int> neighbourhood(const std::vector<int>& control, int seg) {
  const int n = static_cast<int>(control.size());
  std::vector<int> points;
  for (int k = std::max(seg - 1, 0); k < std::min(seg + 3, n); k++) points.push_back(control[static_cast<std::size_t>(k)]);
  return points;
}

// Draw the spline through the control points, `steps` pieces per segment. Returns the points drawn.
Positions catmull_rom(TracedPlane& plane, Tracer& t, const std::vector<int>& control, double alpha, int steps,
                      const std::string& curve, const std::string& state) {
  const int n = static_cast<int>(control.size());
  // One extra point at each end, the mirror image of the second point, so every segment has four.
  std::vector<double> xs{2.0 * plane.x(control[0]) - plane.x(control[1])};
  std::vector<double> ys{2.0 * plane.y(control[0]) - plane.y(control[1])};
  for (int p : control) {
    xs.push_back(plane.x(p));
    ys.push_back(plane.y(p));
  }
  xs.push_back(2.0 * plane.x(control[static_cast<std::size_t>(n - 1)]) - plane.x(control[static_cast<std::size_t>(n - 2)]));
  ys.push_back(2.0 * plane.y(control[static_cast<std::size_t>(n - 1)]) - plane.y(control[static_cast<std::size_t>(n - 2)]));
  std::vector<double> gaps;
  for (std::size_t k = 0; k + 1 < xs.size(); k++) gaps.push_back(knot_gap(xs[k], ys[k], xs[k + 1], ys[k + 1], alpha));

  Positions drawn{{xs[1], ys[1]}};
  plane.path(curve, drawn, false, state);
  for (int seg = 0; seg < n - 1; seg++) {
    const auto a = static_cast<std::size_t>(seg + 1);  // the segment runs from xs[a] to xs[a + 1]
    t.set("segment", "P" + std::to_string(seg) + " to P" + std::to_string(seg + 1));
    plane.mark_all(neighbourhood(control, seg), "frontier");
    plane.mark_all({control[a - 1], control[a]}, "active");
    const auto [mx, my] = tangent(xs, ys, gaps, seg + 1, gaps[a]);
    const auto [nx, ny] = tangent(xs, ys, gaps, seg + 2, gaps[a]);
    // A third of each tangent, drawn from its end of the segment: the handles of the same curve as a Bezier.
    plane.path("tangents", {{xs[a] + mx / 3.0, ys[a] + my / 3.0}, {xs[a], ys[a]}}, false, "pivot");
    plane.path("arriving tangent", {{xs[a + 1], ys[a + 1]}, {xs[a + 1] - nx / 3.0, ys[a + 1] - ny / 3.0}}, false,
               "pivot");
    for (int k = 1; k <= steps; k++) {
      const double s = static_cast<double>(k) / steps;
      const double x = hermite(xs[a], mx, xs[a + 1], nx, s);
      const double y = hermite(ys[a], my, ys[a + 1], ny, s);
      drawn.emplace_back(x, y);
      plane.extend(curve, x, y);
    }
    plane.mark_all(neighbourhood(control, seg), "idle");
  }
  plane.path("tangents", {});
  plane.path("arriving tangent", {});
  return drawn;
}

void run(const Json& input, Tracer& t) {
  t.legend("tree", "Control polygon");
  t.legend("active", "Ends of the segment");
  t.legend("frontier", "Neighbours that set the tangents");
  t.legend("pivot", "Tangent handles");
  TracedPlane plane = t.plane("plane", input["plane"]);
  std::vector<int> control;
  for (const Json& point : input["points"].as_array()) {
    const std::string label = "P" + std::to_string(control.size());
    control.push_back(plane.add(point[0].as_double(), point[1].as_double(), label));
  }
  Positions polygon;
  for (int p : control) polygon.emplace_back(plane.x(p), plane.y(p));
  plane.path("control polygon", polygon, false, "tree");
  const Json::Array& alphas = input["alphas"].as_array();
  for (std::size_t k = 0; k < alphas.size(); k++) {
    const double alpha = alphas[k].as_double();
    const std::string state = STATES[k % 3];
    t.legend(state, "Curve, " + name(alpha));
    t.set("alpha", alpha);
    t.note("The " + name(alpha) + " spline");
    catmull_rom(plane, t, control, alpha, static_cast<int>(input["steps"].as_int()), name(alpha) + " curve", state);
  }
}

ALGOVIZ_TOPIC("geometry/catmull-rom-spline", run)

}  // namespace

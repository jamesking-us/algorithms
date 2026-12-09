// Nelder-Mead: move a triangle downhill by reflecting, expanding, contracting and shrinking it, using values alone.
#include <array>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A surface: with dx and dy measured from (cx, cy), f = a·dx² + b·dy² + c·dx·dy + bend·(y − x²)².
// The first three terms make a tilted bowl; the last bends its floor into a curved valley along y = x².
struct Surface {
  double cx, cy, a, b, c, bend;
};

constexpr double REFLECT = 1.0;   // the reflected point is as far beyond the centroid as the worst corner is before it
constexpr double EXPAND = 2.0;    // an expansion goes twice as far
constexpr double CONTRACT = 0.5;  // a contraction goes half as far
constexpr double SHRINK = 0.5;    // a shrink halves every corner's distance to the best one

// The function to minimise. Lower is better.
double value(const Surface& s, double x, double y) {
  const double dx = x - s.cx;
  const double dy = y - s.cy;
  const double ridge = y - x * x;
  return s.a * dx * dx + s.b * dy * dy + s.c * dx * dy + s.bend * ridge * ridge;
}

// The corners from best (lowest value) to worst. Of equal values the earlier corner ranks higher.
std::array<int, 3> ranking(const std::array<double, 3>& values) {
  std::array<int, 3> order{0, 1, 2};
  for (int i = 1; i < 3; i++) {
    for (int k = i; k > 0 && values[order[k]] < values[order[k - 1]]; k--) std::swap(order[k], order[k - 1]);
  }
  return order;
}

std::vector<std::pair<double, double>> triangle(const std::array<double, 3>& xs, const std::array<double, 3>& ys) {
  return {{xs[0], ys[0]}, {xs[1], ys[1]}, {xs[2], ys[2]}};
}

// Improve the triangle until its corners' values differ by less than the tolerance. Return the best corner.
std::pair<double, double> nelder_mead(TracedPlane& plane, TracedPlot& chart, Tracer& t, const Surface& surface,
                                      const Json& start, double tolerance, int max_iterations) {
  std::array<double, 3> xs{};
  std::array<double, 3> ys{};
  std::array<double, 3> values{};
  std::array<int, 3> corners{};
  for (int k = 0; k < 3; k++) {
    xs[k] = start[k][0].as_double();
    ys[k] = start[k][1].as_double();
    corners[k] = plane.add(xs[k], ys[k], std::string(1, "ABC"[k]));
    plane.probe(corners[k]);
    values[k] = value(surface, xs[k], ys[k]);
  }
  plane.path("simplex", triangle(xs, ys), true);
  std::array<std::string, 3> roles{"idle", "idle", "idle"};
  int evaluations = 3;

  for (int iteration = 0; iteration <= max_iterations; iteration++) {
    const auto [best, middle, worst] = ranking(values);
    // Colour the best and the worst corner, changing only the marks that are out of date.
    const std::array<std::pair<int, const char*>, 3> wanted{{{best, "done"}, {middle, "idle"}, {worst, "active"}}};
    for (const auto& [corner, role] : wanted) {
      if (roles[corner] != role) {
        roles[corner] = role;
        plane.mark(corners[corner], role);
      }
    }
    chart.add("best value", iteration, values[best]);
    if (values[worst] - values[best] < tolerance) {
      t.note("The corners' values agree to within the tolerance: the triangle has closed in on a minimum");
      break;
    }
    if (iteration == max_iterations) {
      t.note("Reached the iterations limit, " + std::to_string(max_iterations));
      break;
    }
    t.set("iteration", iteration + 1);

    // Everything happens on the line from the worst corner through the centroid of the other two.
    const double ox = (xs[best] + xs[middle]) / 2.0;
    const double oy = (ys[best] + ys[middle]) / 2.0;
    const double rx = ox + REFLECT * (ox - xs[worst]);
    const double ry = oy + REFLECT * (oy - ys[worst]);
    const int reflected = plane.add(rx, ry, "reflect", "diamond");
    plane.probe(reflected);
    const double reflected_value = value(surface, rx, ry);
    evaluations++;
    std::vector<int> trials{reflected};
    double new_x = rx;
    double new_y = ry;
    double new_value = reflected_value;
    std::string move = "reflect";

    if (reflected_value < values[best]) {
      // Better than every corner: this direction is good, so try going twice as far.
      const double ex = ox + EXPAND * (rx - ox);
      const double ey = oy + EXPAND * (ry - oy);
      const int expanded = plane.add(ex, ey, "expand", "diamond");
      plane.probe(expanded);
      const double expanded_value = value(surface, ex, ey);
      evaluations++;
      trials.push_back(expanded);
      if (expanded_value < reflected_value) {
        plane.mark(reflected, "rejected");
        new_x = ex;
        new_y = ey;
        new_value = expanded_value;
        move = "expand";
      } else {
        plane.mark(expanded, "rejected");
      }
    } else if (reflected_value >= values[middle]) {
      // No better than the middle corner: the step was too long. Try a point between.
      double cx = 0.0;
      double cy = 0.0;
      double to_beat = 0.0;
      if (reflected_value < values[worst]) {
        cx = ox + CONTRACT * (rx - ox);  // outside: halfway out towards the reflected point
        cy = oy + CONTRACT * (ry - oy);
        to_beat = reflected_value;
      } else {
        cx = ox + CONTRACT * (xs[worst] - ox);  // inside: halfway back towards the worst corner
        cy = oy + CONTRACT * (ys[worst] - oy);
        to_beat = values[worst];
      }
      const int contracted = plane.add(cx, cy, "contract", "diamond");
      plane.probe(contracted);
      const double contracted_value = value(surface, cx, cy);
      evaluations++;
      trials.push_back(contracted);
      plane.mark(reflected, "rejected");
      if (contracted_value < to_beat) {
        new_x = cx;
        new_y = cy;
        new_value = contracted_value;
        move = "contract";
      } else {
        plane.mark(contracted, "rejected");
        move = "shrink";
      }
    }

    t.set("move", move);
    if (move == "shrink") {
      // Nothing on the line helps: pull both other corners halfway towards the best one.
      plane.remove_all(trials);
      for (const int k : {middle, worst}) {
        xs[k] = xs[best] + SHRINK * (xs[k] - xs[best]);
        ys[k] = ys[best] + SHRINK * (ys[k] - ys[best]);
        plane.move(corners[k], xs[k], ys[k]);
        plane.probe(corners[k]);
        values[k] = value(surface, xs[k], ys[k]);
        evaluations++;
      }
    } else {
      // The worst corner jumps to the accepted point.
      xs[worst] = new_x;
      ys[worst] = new_y;
      values[worst] = new_value;
      plane.move(corners[worst], new_x, new_y);
      plane.remove_all(trials);
    }
    plane.path("simplex", triangle(xs, ys), true);
    t.set("evaluations", evaluations);
  }

  const int best = ranking(values)[0];
  plane.mark(corners[best], "path");
  return {xs[best], ys[best]};
}

void run(const Json& input, Tracer& t) {
  const Json& shape = input["surface"];
  const Surface surface{shape[0].as_double(), shape[1].as_double(), shape[2].as_double(),
                        shape[3].as_double(), shape[4].as_double(), shape[5].as_double()};
  TracedPlane plane = t.plane("landscape", input["plane"]);
  plane.set_field(41, 41, [&](double x, double y) { return value(surface, x, y); });
  t.legend("done", "Best corner");
  t.legend("active", "Worst corner");
  t.note("Lower is better. The method sees only values at points, never a slope");
  TracedPlot chart = t.plot("progress", {"best value"}, "iteration", "value");
  nelder_mead(plane, chart, t, surface, input["start"], input["tolerance"].as_double(),
              static_cast<int>(input["max_iterations"].as_int()));
}

ALGOVIZ_TOPIC("optimization/nelder-mead", run);

}  // namespace

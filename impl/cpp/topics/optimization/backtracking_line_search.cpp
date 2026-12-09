// Backtracking line search: halve a trial step until it lowers the function by enough (the Armijo condition),
// then take it.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A surface: with dx and dy measured from (cx, cy), f = a·dx² + b·dy² + c·dx·dy + bend·(y − x²)²:
// a tilted bowl whose floor the last term bends.
struct Surface {
  double cx, cy, a, b, c, bend;
};

constexpr int SAMPLES = 32;  // points on the drawn slice
constexpr int MAX_HALVINGS = 30;

// The function to minimise. Lower is better.
double value(const Surface& s, double x, double y) {
  const double dx = x - s.cx;
  const double dy = y - s.cy;
  const double ridge = y - x * x;
  return s.a * dx * dx + s.b * dy * dy + s.c * dx * dy + s.bend * ridge * ridge;
}

// The slope along x and along y.
std::pair<double, double> gradient(const Surface& s, double x, double y) {
  const double dx = x - s.cx;
  const double dy = y - s.cy;
  const double ridge = y - x * x;
  return {2.0 * s.a * dx + s.c * dy - 4.0 * s.bend * x * ridge, 2.0 * s.b * dy + s.c * dx + 2.0 * s.bend * ridge};
}

double clamp(double v, double low, double high) { return std::min(std::max(v, low), high); }

// Gradient descent whose every step length is found by backtracking. Return where it stops.
//
// The slice shows the function along the downhill direction, rescaled so that the first trial step is 1
// wide and the drop the slope predicts for it is 1 deep: the tangent line always runs from (0, 0) to
// (1, −1), and the Armijo line from (0, 0) to (1, −sufficient).
std::pair<double, double> descend(TracedPlane& landscape, TracedPlane& slice, TracedPlot& chart, Tracer& t,
                                  const Surface& surface, std::pair<double, double> start, double first_step,
                                  double sufficient, double tolerance, int max_steps) {
  double x = start.first;
  double y = start.second;
  const int walker = landscape.add(x, y, "x");
  landscape.path("trail", {{x, y}}, false, "path");
  double here = value(surface, x, y);
  chart.add("value", 0, here);
  const double limit = tolerance * tolerance;  // compare squared slopes, so no square root is needed
  std::vector<int> trials;
  int evaluations = 0;

  for (int step = 1; step <= max_steps; step++) {
    landscape.probe(walker);
    const auto [gx, gy] = gradient(surface, x, y);
    const double slope2 = gx * gx + gy * gy;  // the slope along the downhill direction is −slope2
    if (slope2 < limit) {
      t.note("The slope is below the tolerance: stop");
      return {x, y};
    }
    t.set("step", step);
    slice.remove_all(trials);
    trials.clear();
    const double scale = first_step * slope2;  // the drop the tangent predicts for the first trial step
    std::vector<std::pair<double, double>> curve;
    for (int k = 0; k <= SAMPLES; k++) {
      const double share = static_cast<double>(k) / SAMPLES;
      const double along = value(surface, x - first_step * share * gx, y - first_step * share * gy);
      curve.emplace_back(share, clamp((along - here) / scale, slice.y_min(), slice.y_max()));
    }
    slice.path("f along the step", curve);

    double alpha = first_step;
    int halvings = 0;
    const int trial = landscape.add(x, y, "trial", "diamond");
    double tx = x;
    double ty = y;
    double there = here;
    while (true) {
      tx = x - alpha * gx;
      ty = y - alpha * gy;
      landscape.move(trial, clamp(tx, landscape.x_min(), landscape.x_max()),
                     clamp(ty, landscape.y_min(), landscape.y_max()));
      there = value(surface, tx, ty);
      evaluations++;
      const int point = slice.add(alpha / first_step, clamp((there - here) / scale, slice.y_min(), slice.y_max()),
                                  std::nullopt, "diamond");
      slice.probe(point);
      trials.push_back(point);
      // Armijo: the step must achieve at least a fixed share of the drop the slope promises.
      if (there <= here - sufficient * alpha * slope2) {
        slice.mark(point, "done");
        break;
      }
      slice.mark(point, "rejected");
      if (halvings == MAX_HALVINGS) {
        t.note("The step has shrunk to nothing without enough decrease: stop");
        landscape.remove(trial);
        return {x, y};
      }
      alpha = alpha / 2.0;
      halvings++;
    }
    t.set("halvings", halvings);
    t.set("step size", alpha);
    t.set("evaluations", evaluations);
    landscape.remove(trial);
    x = tx;
    y = ty;
    here = there;
    landscape.move(walker, x, y);
    landscape.extend("trail", x, y);
    chart.add("value", step, here);
  }

  t.note("Reached the steps limit, " + std::to_string(max_steps));
  return {x, y};
}

void run(const Json& input, Tracer& t) {
  const Json& shape = input["surface"];
  const Surface surface{shape[0].as_double(), shape[1].as_double(), shape[2].as_double(),
                        shape[3].as_double(), shape[4].as_double(), shape[5].as_double()};
  TracedPlane landscape = t.plane("landscape", input["plane"]);
  landscape.set_field(41, 41, [&](double x, double y) { return value(surface, x, y); });
  TracedPlane slice = t.plane("slice", input["slice"]);
  const double sufficient = input["sufficient"].as_double();
  slice.path("tangent", {{0.0, 0.0}, {1.0, -1.0}});
  slice.path("Armijo line", {{0.0, 0.0}, {1.0, -sufficient}}, false, "frontier");
  t.legend("frontier", "Armijo line");
  t.legend("done", "Accepted step");
  t.note("Lower is better. Each step goes downhill; the slice below shows the function along that direction");
  TracedPlot chart = t.plot("value", {"value"}, "step", "value");
  descend(landscape, slice, chart, t, surface, {input["start"][0].as_double(), input["start"][1].as_double()},
          input["first_step"].as_double(), sufficient, input["tolerance"].as_double(),
          static_cast<int>(input["max_steps"].as_int()));
}

ALGOVIZ_TOPIC("optimization/backtracking-line-search", run);

}  // namespace

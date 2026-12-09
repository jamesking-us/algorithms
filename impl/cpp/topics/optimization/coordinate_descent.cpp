// Coordinate descent: minimise along one axis at a time, raced against gradient descent from the same start.
#include <algorithm>
#include <string>
#include <utility>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// f = a·dx² + b·dy² + c·dx·dy with dx and dy measured from the bowl's lowest point (cx, cy).
// The cross term c tilts the bowl away from the axes; 4ab > c² keeps it a bowl.
struct Bowl {
  double cx, cy, a, b, c;
};

// The function to minimise. Lower is better.
double value(const Bowl& bowl, double x, double y) {
  const double dx = x - bowl.cx;
  const double dy = y - bowl.cy;
  return bowl.a * dx * dx + bowl.b * dy * dy + bowl.c * dx * dy;
}

// The slope along x and along y.
std::pair<double, double> gradient(const Bowl& bowl, double x, double y) {
  const double dx = x - bowl.cx;
  const double dy = y - bowl.cy;
  return {2.0 * bowl.a * dx + bowl.c * dy, 2.0 * bowl.b * dy + bowl.c * dx};
}

// The lowest point of the bowl along the horizontal line through y: where the slope along x is zero.
double best_x(const Bowl& bowl, double y) { return bowl.cx - bowl.c * (y - bowl.cy) / (2.0 * bowl.a); }

// The lowest point along the vertical line through x.
double best_y(const Bowl& bowl, double x) { return bowl.cy - bowl.c * (x - bowl.cx) / (2.0 * bowl.b); }

// One step of each method in turn until both have settled or the steps run out.
void race(TracedPlane& plane, TracedPlot& chart, Tracer& t, const Bowl& bowl, std::pair<double, double> start,
          double rate, double tolerance, int max_steps) {
  double cd_x = start.first;
  double cd_y = start.second;
  double gd_x = start.first;
  double gd_y = start.second;
  const int coordinate = plane.add(cd_x, cd_y, "coordinate");
  plane.path("coordinate trail", {{cd_x, cd_y}}, false, "tree");
  const int gradient_walker = plane.add(gd_x, gd_y, "gradient");
  plane.path("gradient trail", {{gd_x, gd_y}}, false, "active");
  chart.add("coordinate", 0, value(bowl, cd_x, cd_y));
  chart.add("gradient", 0, value(bowl, gd_x, gd_y));
  bool cd_running = true;
  bool gd_running = true;
  const double limit = tolerance * tolerance;  // compare squared slopes, so no square root is needed

  for (int step = 1; step <= max_steps; step++) {
    if (!cd_running && !gd_running) break;
    t.set("step", step);
    if (cd_running) {
      const auto [gx, gy] = gradient(bowl, cd_x, cd_y);
      if (gx * gx + gy * gy < limit) {
        cd_running = false;
        plane.mark(coordinate, "done");
        plane.path("line", {});
        t.set("coordinate settled after", step - 1);
      } else {
        // Odd steps search along x, even steps along y; each jumps straight to the lowest point of its line.
        if (step % 2 == 1) {
          plane.path("line", {{plane.x_min(), cd_y}, {plane.x_max(), cd_y}}, false, "frontier");
          cd_x = best_x(bowl, cd_y);
        } else {
          plane.path("line", {{cd_x, plane.y_min()}, {cd_x, plane.y_max()}}, false, "frontier");
          cd_y = best_y(bowl, cd_x);
        }
        plane.move(coordinate, cd_x, cd_y);
        plane.extend("coordinate trail", cd_x, cd_y);
        chart.add("coordinate", step, value(bowl, cd_x, cd_y));
      }
    }
    if (gd_running) {
      const auto [gx, gy] = gradient(bowl, gd_x, gd_y);
      if (gx * gx + gy * gy < limit) {
        gd_running = false;
        plane.mark(gradient_walker, "done");
        t.set("gradient settled after", step - 1);
      } else {
        // Both coordinates at once, a fixed share of the slope; the edge of the map stops a step.
        gd_x = std::min(std::max(gd_x - rate * gx, plane.x_min()), plane.x_max());
        gd_y = std::min(std::max(gd_y - rate * gy, plane.y_min()), plane.y_max());
        plane.move(gradient_walker, gd_x, gd_y);
        plane.extend("gradient trail", gd_x, gd_y);
        chart.add("gradient", step, value(bowl, gd_x, gd_y));
      }
    }
  }

  if (cd_running || gd_running) t.note("Reached the steps limit, " + std::to_string(max_steps));
}

void run(const Json& input, Tracer& t) {
  const Json& shape = input["bowl"];
  const Bowl bowl{shape[0].as_double(), shape[1].as_double(), shape[2].as_double(), shape[3].as_double(),
                  shape[4].as_double()};
  TracedPlane plane = t.plane("landscape", input["plane"]);
  plane.set_field(41, 41, [&](double x, double y) { return value(bowl, x, y); });
  t.legend("frontier", "Line being searched");
  t.legend("tree", "Coordinate descent");
  t.legend("active", "Gradient descent");
  t.note("Lower is better. Coordinate descent changes one coordinate per step; gradient descent changes both");
  TracedPlot chart = t.plot("value", {"coordinate", "gradient"}, "step", "value");
  race(plane, chart, t, bowl, {input["start"][0].as_double(), input["start"][1].as_double()},
       input["rate"].as_double(), input["tolerance"].as_double(), static_cast<int>(input["max_steps"].as_int()));
}

ALGOVIZ_TOPIC("optimization/coordinate-descent", run);

}  // namespace

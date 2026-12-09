// Mean shift: move a window to the mean of the points inside it until it stops; where it stops is a peak of the density.
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int SIDES = 32;

using Line = std::vector<std::pair<double, double>>;

// A polygon of SIDES corners standing in for the window's edge.
Line circle(double x, double y, double radius) {
  Line corners;
  for (int k = 0; k < SIDES; k++) {
    const double angle = 2.0 * fmath::PI * k / SIDES;
    corners.emplace_back(x + radius * fmath::cos(angle), y + radius * fmath::sin(angle));
  }
  return corners;
}

// The density that a flat window climbs: every point within `reach` adds 1 - (distance / reach)².
double density(const std::vector<double>& xs, const std::vector<double>& ys, double reach, double x, double y) {
  double total = 0.0;
  for (std::size_t i = 0; i < xs.size(); i++) {
    const double dx = x - xs[i];
    const double dy = y - ys[i];
    const double closeness = 1.0 - (dx * dx + dy * dy) / (reach * reach);
    if (closeness > 0.0) total += closeness;
  }
  return total;
}

// The mean of the points within `reach` of (x, y), and how many there are. Distances are compared squared.
std::tuple<double, double, int> window_mean(const std::vector<double>& xs, const std::vector<double>& ys,
                                            double reach, double x, double y) {
  double sum_x = 0.0;
  double sum_y = 0.0;
  int count = 0;
  for (std::size_t i = 0; i < xs.size(); i++) {
    const double dx = xs[i] - x;
    const double dy = ys[i] - y;
    if (dx * dx + dy * dy <= reach * reach) {
      sum_x += xs[i];
      sum_y += ys[i];
      count++;
    }
  }
  if (count == 0) return {x, y, 0};
  return {sum_x / count, sum_y / count, count};
}

// Climb from every point in turn. Return the number of the peak each point climbs to.
std::vector<int> mean_shift(TracedPlane& plane, Tracer& t, const std::vector<int>& points, double reach,
                            int max_steps) {
  std::vector<double> xs;
  std::vector<double> ys;
  for (int p : points) {
    xs.push_back(plane.x(p));
    ys.push_back(plane.y(p));
  }
  std::vector<int> peaks;
  std::vector<int> assignment;
  for (std::size_t i = 0; i < points.size(); i++) {
    plane.mark(points[i], "active");
    double x = xs[i];
    double y = ys[i];
    const int climber = plane.add(x, y, std::nullopt, "diamond");
    plane.path("window", circle(x, y, reach), true, std::string("active"));
    plane.path("climb", {{x, y}}, false, std::string("path"));
    for (int step = 1; step <= max_steps; step++) {
      const auto [next_x, next_y, count] = window_mean(xs, ys, reach, x, y);
      t.set("in window", count);
      if (next_x == x && next_y == y) break;  // the window is already centred on the mean of what it holds: a peak
      x = next_x;
      y = next_y;
      plane.move(climber, x, y);
      plane.extend("climb", x, y);
      plane.path("window", circle(x, y, reach), true, std::string("active"));
    }

    // Peaks closer together than half a window are the same peak, reached by different routes.
    int found = -1;
    for (int k = 0; k < static_cast<int>(peaks.size()); k++) {
      const double dx = plane.x(peaks[k]) - x;
      const double dy = plane.y(peaks[k]) - y;
      if (found < 0 && dx * dx + dy * dy < reach * reach / 4.0) found = k;
    }
    if (found < 0) {
      found = static_cast<int>(peaks.size());
      peaks.push_back(climber);
      plane.group(climber, found);
      t.set("peaks", static_cast<int>(peaks.size()));
    } else {
      plane.remove(climber);
    }
    plane.mark(points[i], "idle");
    plane.group(points[i], found);
    assignment.push_back(found);
  }
  plane.path("window", {});
  plane.path("climb", {});
  return assignment;
}

void run(const Json& input, Tracer& t) {
  t.legend("active", "Window");
  t.legend("path", "Climb");
  TracedPlane plane = t.plane("data", input["plane"]);
  std::vector<double> xs;
  std::vector<double> ys;
  for (const Json& at : input["points"].as_array()) {
    xs.push_back(at[0].as_double());
    ys.push_back(at[1].as_double());
  }
  const double reach = input["bandwidth"].as_double();
  plane.set_field(31, 31, [&](double x, double y) { return density(xs, ys, reach, x, y); }, input["relief"].as_bool());
  std::vector<int> points;
  for (std::size_t i = 0; i < xs.size(); i++) points.push_back(plane.add(xs[i], ys[i]));
  t.set("bandwidth", reach);
  mean_shift(plane, t, points, reach, static_cast<int>(input["max_steps"].as_int()));
}

ALGOVIZ_TOPIC("machine-learning/mean-shift", run)

}  // namespace

// Random walks on the square lattice: at every step, move one unit up, right, down or left at random.
//
// After n steps a walker is typically about the square root of n from where it started, not n:
// the steps point every which way and mostly cancel. A self-avoiding walk never steps onto a site
// it has already visited, and so can walk itself into a dead end.
#include <cmath>
#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int DX[4] = {0, 1, 0, -1};  // up, right, down, left
const int DY[4] = {1, 0, -1, 0};
const std::vector<std::string> TRAILS = {"tree", "active", "done", "pivot"};  // a colour for each walker's trail

std::string trail_name(int k) {
  return "walker " + std::to_string(k + 1);
}

// Several independent walkers, all starting at the origin and stepping together. Returns where they end.
std::vector<std::pair<int, int>> random_walks(TracedPlane& plane, TracedPlot& chart, int walkers, int steps, Prng& prng) {
  std::vector<int> x(walkers, 0);
  std::vector<int> y(walkers, 0);
  std::vector<int> points;
  for (int k = 0; k < walkers; k++) {
    points.push_back(plane.add(0, 0));
    plane.group(points[k], k);
    plane.path(trail_name(k), {{0.0, 0.0}}, false, TRAILS[k % TRAILS.size()]);
  }
  for (int n = 1; n <= steps; n++) {
    int total = 0;  // the sum of the squared distances from the origin
    for (int k = 0; k < walkers; k++) {
      const int d = prng.next_int(4);
      x[k] += DX[d];
      y[k] += DY[d];
      plane.move(points[k], x[k], y[k]);
      plane.extend(trail_name(k), x[k], y[k]);
      total += x[k] * x[k] + y[k] * y[k];
    }
    chart.add("distance", n, std::sqrt(static_cast<double>(total) / walkers));
    chart.add("√n", n, std::sqrt(static_cast<double>(n)));
  }
  std::vector<std::pair<int, int>> ends;
  for (int k = 0; k < walkers; k++) {
    ends.emplace_back(x[k], y[k]);
  }
  return ends;
}

// One walker that only steps onto sites it has not visited. Stops after `steps` or when it is trapped.
// Returns the sites it visited, in order.
std::vector<std::pair<int, int>> self_avoiding_walk(TracedPlane& plane, TracedPlot& chart, Tracer& t, int steps,
                                                    Prng& prng) {
  int x = 0;
  int y = 0;
  std::set<std::pair<int, int>> visited = {{0, 0}};
  std::vector<std::pair<int, int>> sites = {{0, 0}};
  const int walker = plane.add(0, 0);
  plane.group(walker, 0);
  plane.path(trail_name(0), {{0.0, 0.0}}, false, TRAILS[0]);
  for (int n = 1; n <= steps; n++) {
    std::vector<int> free;
    for (int d = 0; d < 4; d++) {
      if (!visited.count({x + DX[d], y + DY[d]})) {
        free.push_back(d);
      }
    }
    if (free.empty()) {
      plane.mark(walker, "rejected");
      t.note("Trapped after " + std::to_string(n - 1) + " steps: every neighbouring site has been visited already.");
      break;
    }
    const int d = free[prng.next_int(static_cast<int>(free.size()))];
    x += DX[d];
    y += DY[d];
    visited.insert({x, y});
    sites.emplace_back(x, y);
    plane.move(walker, x, y);
    plane.extend(trail_name(0), x, y);
    t.set("choices", static_cast<int>(free.size()));
    chart.add("distance", n, std::sqrt(static_cast<double>(x * x + y * y)));
    chart.add("√n", n, std::sqrt(static_cast<double>(n)));
  }
  return sites;
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("lattice", input["plane"]);
  TracedPlot chart = t.plot("distance", {"distance", "√n"}, "steps", "distance from the start");
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  if (input["self_avoiding"].as_bool()) {
    self_avoiding_walk(plane, chart, t, static_cast<int>(input["steps"].as_int()), prng);
  } else {
    random_walks(plane, chart, static_cast<int>(input["walkers"].as_int()), static_cast<int>(input["steps"].as_int()),
                 prng);
  }
}

ALGOVIZ_TOPIC("simulation/random-walk", run)

}  // namespace

// Hill climbing: keep stepping to the highest neighbouring position until no neighbour is higher.
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

struct Hill {
  double cx, cy, tall, wide;
};

struct Direction {
  int dx, dy;
};

// Where the neighbours of a position lie, in steps: north, east, south and west, then the four diagonals.
constexpr std::array<Direction, 8> DIRECTIONS{{{0, 1}, {1, 0}, {0, -1}, {-1, 0}, {1, 1}, {1, -1}, {-1, -1}, {-1, 1}}};

// The landscape: a sum of smooth hills. This is what the climber tries to raise.
double height(const std::vector<Hill>& hills, double x, double y) {
  double total = 0.0;
  for (const Hill& hill : hills) {
    const double dx = x - hill.cx;
    const double dy = y - hill.cy;
    total += hill.tall * fmath::exp(-(dx * dx + dy * dy) / (2.0 * hill.wide * hill.wide));
  }
  return total;
}

// Move the climber uphill until it stands on a local maximum. Return the height it reaches.
double climb(TracedPlane& plane, Tracer& t, const std::vector<Hill>& hills, int climber, const std::string& trail,
             double step, int directions) {
  double here = height(hills, plane.x(climber), plane.y(climber));
  while (true) {
    t.set("height", here);
    // Look one step away in each direction and remember the highest neighbour that beats this position.
    int best = -1;
    double best_height = here;
    std::vector<int> neighbours;
    for (int d = 0; d < directions; d++) {
      const Direction& direction = DIRECTIONS[static_cast<std::size_t>(d)];
      const double x = plane.x(climber) + direction.dx * step;
      const double y = plane.y(climber) + direction.dy * step;
      if (x < plane.x_min() || x > plane.x_max() || y < plane.y_min() || y > plane.y_max()) {
        continue;  // there is no ground beyond the edge
      }
      const int neighbour = plane.add(x, y);
      plane.probe(neighbour);
      neighbours.push_back(neighbour);
      const double there = height(hills, x, y);
      if (there > best_height) {
        best = neighbour;
        best_height = there;
      }
    }

    if (best == -1) {
      t.note("No neighbour is higher: this is a local maximum");
      plane.remove_all(neighbours);
      return here;
    }
    plane.mark(best, "active");
    plane.move(climber, plane.x(best), plane.y(best));
    plane.extend(trail, plane.x(best), plane.y(best));
    plane.remove_all(neighbours);
    here = best_height;
  }
}

// Climb from the start, then from `restarts` random places. Return the highest position reached.
std::pair<double, double> hill_climbing(TracedPlane& plane, Tracer& t, const std::vector<Hill>& hills,
                                        std::pair<double, double> start, double step, int directions, int restarts,
                                        Prng& prng) {
  double x = start.first;
  double y = start.second;
  int best = -1;
  double best_height = 0.0;
  for (int attempt = 0; attempt <= restarts; attempt++) {
    if (attempt > 0) {
      // A restart: begin again somewhere chosen at random.
      t.set("climb", attempt + 1);
      x = plane.x_min() + prng.next_double() * (plane.x_max() - plane.x_min());
      y = plane.y_min() + prng.next_double() * (plane.y_max() - plane.y_min());
    }
    const int climber = plane.add(x, y, "climber");
    plane.probe(climber);
    const std::string trail = attempt == 0 ? "trail" : "trail " + std::to_string(attempt + 1);
    plane.path(trail, {{x, y}});
    const double reached = climb(plane, t, hills, climber, trail, step, directions);

    // Keep whichever climber stands higher: the best so far, or this one.
    if (best == -1 || reached > best_height) {
      if (best != -1) plane.remove(best);
      best = climber;
      best_height = reached;
      plane.mark(best, "done");
    } else {
      plane.remove(climber);
    }
    t.set("best height", best_height);
  }

  plane.mark(best, "path");
  return {plane.x(best), plane.y(best)};
}

void run(const Json& input, Tracer& t) {
  std::vector<Hill> hills;
  for (const Json& hill : input["hills"].as_array()) {
    hills.push_back({hill[0].as_double(), hill[1].as_double(), hill[2].as_double(), hill[3].as_double()});
  }
  TracedPlane plane = t.plane("landscape", input["plane"]);
  plane.set_field(33, 33, [&](double x, double y) { return height(hills, x, y); }, true);
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  hill_climbing(plane, t, hills, {input["start"][0].as_double(), input["start"][1].as_double()},
                input["step"].as_double(), static_cast<int>(input["directions"].as_int()),
                static_cast<int>(input["restarts"].as_int()), prng);
}

ALGOVIZ_TOPIC("optimization/hill-climbing", run);

}  // namespace

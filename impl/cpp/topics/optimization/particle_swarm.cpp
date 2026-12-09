// Particle swarm: particles fly over a landscape, each drawn to its own best find and to the swarm's.
#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

struct Hill {
  double cx, cy, tall, wide;
};

// The landscape: a sum of smooth hills. This is what the swarm tries to raise.
double height(const std::vector<Hill>& hills, double x, double y) {
  double total = 0.0;
  for (const Hill& hill : hills) {
    const double dx = x - hill.cx;
    const double dy = y - hill.cy;
    total += hill.tall * fmath::exp(-(dx * dx + dy * dy) / (2.0 * hill.wide * hill.wide));
  }
  return total;
}

// Return the best position any particle visited.
std::pair<double, double> particle_swarm(TracedPlane& plane, TracedPlot& chart, Tracer& t, const std::vector<Hill>& hills,
                                         int size, int iterations, double inertia, double cognitive, double social,
                                         Prng& prng) {
  std::vector<int> particles;
  std::vector<double> vx(static_cast<std::size_t>(size), 0.0);
  std::vector<double> vy(static_cast<std::size_t>(size), 0.0);
  // Each particle remembers the best place it has been. The leader is the particle whose
  // memory is the highest of all, so its memory is the swarm's best.
  std::vector<double> best_x;
  std::vector<double> best_y;
  std::vector<double> best_height;
  std::size_t leader = 0;
  double total = 0.0;
  for (std::size_t i = 0; i < static_cast<std::size_t>(size); i++) {
    const double x = plane.x_min() + prng.next_double() * (plane.x_max() - plane.x_min());
    const double y = plane.y_min() + prng.next_double() * (plane.y_max() - plane.y_min());
    const int particle = plane.add(x, y);
    plane.probe(particle);
    particles.push_back(particle);
    best_x.push_back(x);
    best_y.push_back(y);
    best_height.push_back(height(hills, x, y));
    total += best_height[i];
    if (best_height[i] > best_height[leader]) leader = i;
  }
  plane.mark(particles[leader], "active");
  const int best = plane.add(best_x[leader], best_y[leader], "best", "diamond");
  chart.add("best", 0, best_height[leader]);
  chart.add("mean", 0, total / size);

  for (int iteration = 1; iteration <= iterations; iteration++) {
    t.set("iteration", iteration);
    total = 0.0;
    for (std::size_t i = 0; i < particles.size(); i++) {
      double x = plane.x(particles[i]);
      double y = plane.y(particles[i]);
      // New velocity: some of the old one, plus a random pull towards the particle's
      // own best place, plus a random pull towards the swarm's best place.
      double own = prng.next_double();
      double swarm = prng.next_double();
      vx[i] = inertia * vx[i] + cognitive * own * (best_x[i] - x) + social * swarm * (best_x[leader] - x);
      own = prng.next_double();
      swarm = prng.next_double();
      vy[i] = inertia * vy[i] + cognitive * own * (best_y[i] - y) + social * swarm * (best_y[leader] - y);
      // Move, staying on the map.
      x = std::min(std::max(x + vx[i], plane.x_min()), plane.x_max());
      y = std::min(std::max(y + vy[i], plane.y_min()), plane.y_max());
      plane.move(particles[i], x, y);
      plane.probe(particles[i]);
      const double here = height(hills, x, y);
      total += here;

      if (here > best_height[i]) {
        best_x[i] = x;
        best_y[i] = y;
        best_height[i] = here;
        if (here > best_height[leader]) {
          // Another particle has beaten the swarm's best: it becomes the leader.
          plane.mark(particles[leader], "idle");
          leader = i;
          plane.mark(particles[leader], "active");
        }
        if (i == leader) plane.move(best, x, y);
      }
    }
    chart.add("best", iteration, best_height[leader]);
    chart.add("mean", iteration, total / size);
  }

  plane.mark(best, "path");
  return {best_x[leader], best_y[leader]};
}

void run(const Json& input, Tracer& t) {
  std::vector<Hill> hills;
  for (const Json& hill : input["hills"].as_array()) {
    hills.push_back({hill[0].as_double(), hill[1].as_double(), hill[2].as_double(), hill[3].as_double()});
  }
  TracedPlane plane = t.plane("landscape", input["plane"]);
  plane.set_field(33, 33, [&](double x, double y) { return height(hills, x, y); }, true);
  TracedPlot chart = t.plot("height", {"best", "mean"}, "iteration", "height");
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  particle_swarm(plane, chart, t, hills, static_cast<int>(input["particles"].as_int()),
                 static_cast<int>(input["iterations"].as_int()), input["inertia"].as_double(),
                 input["cognitive"].as_double(), input["social"].as_double(), prng);
}

ALGOVIZ_TOPIC("optimization/particle-swarm", run);

}  // namespace

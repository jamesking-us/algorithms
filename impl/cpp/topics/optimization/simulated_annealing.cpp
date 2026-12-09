// Simulated annealing: a random walk that always accepts a rise and, while it is hot, often accepts a drop.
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

// The landscape: a sum of smooth hills. This is what the walker tries to raise.
double height(const std::vector<Hill>& hills, double x, double y) {
  double total = 0.0;
  for (const Hill& hill : hills) {
    const double dx = x - hill.cx;
    const double dy = y - hill.cy;
    total += hill.tall * fmath::exp(-(dx * dx + dy * dy) / (2.0 * hill.wide * hill.wide));
  }
  return total;
}

// Walk for `steps` proposals, cooling after each one. Return the highest position visited.
std::pair<double, double> simulated_annealing(TracedPlane& plane, TracedPlot& chart, Tracer& t,
                                              const std::vector<Hill>& hills, std::pair<double, double> start,
                                              double spread, double temperature, double cooling, int steps,
                                              Prng& prng) {
  double x = start.first;
  double y = start.second;
  double here = height(hills, x, y);
  const int walker = plane.add(x, y, "walker");
  plane.probe(walker);
  plane.path("trail", {{x, y}});
  double best_x = x;
  double best_y = y;
  double best_height = here;
  t.set("best height", best_height);
  chart.add("height", 0, here);
  chart.add("heat", 0, temperature);
  int drops = 0;

  for (int step = 1; step <= steps; step++) {
    // Propose a random position near the walker, kept on the map.
    const double new_x = std::min(std::max(x + prng.next_gaussian() * spread, plane.x_min()), plane.x_max());
    const double new_y = std::min(std::max(y + prng.next_gaussian() * spread, plane.y_min()), plane.y_max());
    const int proposal = plane.add(new_x, new_y, "proposal");
    plane.probe(proposal);
    const double there = height(hills, new_x, new_y);

    // A rise is always accepted. A drop is accepted with a probability that shrinks
    // as the drop gets deeper and as the temperature falls.
    bool accepted = there >= here;
    if (!accepted && prng.next_double() < fmath::exp(-(here - there) / temperature)) {
      accepted = true;
      drops++;
      t.set("drops accepted", drops);
    }
    if (accepted) {
      x = new_x;
      y = new_y;
      here = there;
      plane.move(walker, x, y);
      plane.extend("trail", x, y);
    } else {
      plane.mark(proposal, "rejected");
    }
    plane.remove(proposal);

    if (here > best_height) {
      best_x = x;
      best_y = y;
      best_height = here;
      t.set("best height", best_height);
    }
    temperature = temperature * cooling;
    chart.add("height", step, here);
    chart.add("heat", step, temperature);
  }

  // The answer is the best position seen, which need not be where the walker stopped.
  if (here < best_height) {
    t.note("Return to the best position seen");
    plane.move(walker, best_x, best_y);
  }
  plane.mark(walker, "path");
  return {best_x, best_y};
}

void run(const Json& input, Tracer& t) {
  std::vector<Hill> hills;
  for (const Json& hill : input["hills"].as_array()) {
    hills.push_back({hill[0].as_double(), hill[1].as_double(), hill[2].as_double(), hill[3].as_double()});
  }
  TracedPlane plane = t.plane("landscape", input["plane"]);
  plane.set_field(33, 33, [&](double x, double y) { return height(hills, x, y); }, true);
  TracedPlot chart = t.plot("progress", {"height", "heat"}, "step");
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  simulated_annealing(plane, chart, t, hills, {input["start"][0].as_double(), input["start"][1].as_double()},
                      input["spread"].as_double(), input["temperature"].as_double(), input["cooling"].as_double(),
                      static_cast<int>(input["steps"].as_int()), prng);
}

ALGOVIZ_TOPIC("optimization/simulated-annealing", run);

}  // namespace

// Differential evolution (DE/rand/1/bin): move a population downhill by the differences between members.
#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A surface. With dx and dy measured from (cx, cy),
// f = a·dx² + b·dy² + ripple·(2 − cos(frequency·dx) − cos(frequency·dy)).
// It is a bowl with its lowest point, 0, at (cx, cy); a positive ripple adds a grid of dips to it.
struct Surface {
  double cx, cy, a, b, ripple, frequency;
};

// The function to minimise. Lower is better.
double value(const Surface& surface, double x, double y) {
  const double dx = x - surface.cx;
  const double dy = y - surface.cy;
  const double bowl = surface.a * dx * dx + surface.b * dy * dy;
  const double dips = 2.0 - fmath::cos(surface.frequency * dx) - fmath::cos(surface.frequency * dy);
  return bowl + surface.ripple * dips;
}

// Three different members of the population, none of them the target.
std::array<int, 3> pick_donors(Prng& prng, int size, int target) {
  std::vector<int> donors;
  while (donors.size() < 3) {
    const int candidate = prng.next_int(size);
    if (candidate != target && std::find(donors.begin(), donors.end(), candidate) == donors.end()) {
      donors.push_back(candidate);
    }
  }
  return {donors[0], donors[1], donors[2]};
}

// The index of the smallest value; the earliest one if several are equal.
int lowest(const std::vector<double>& values) {
  int best = 0;
  for (int i = 1; i < static_cast<int>(values.size()); i++) {
    if (values[i] < values[best]) best = i;
  }
  return best;
}

// Add this generation's best and mean value to the chart.
void record(TracedPlot& chart, Tracer& t, int generation, const std::vector<double>& values) {
  double total = 0.0;
  for (double v : values) total += v;
  const double best = values[lowest(values)];
  chart.add("best", generation, best);
  chart.add("mean", generation, total / static_cast<double>(values.size()));
  t.set("best value", best);
}

// Return the best position found. The population needs at least four members.
//
// A member that is replaced moves at once, so later trials in the same generation already use it.
// The first `detailed` generations are traced step by step; after that only the moves are.
std::pair<double, double> differential_evolution(TracedPlane& plane, TracedPlot& chart, Tracer& t,
                                                 const Surface& surface, int size, int generations, double weight,
                                                 double crossover, int detailed, Prng& prng) {
  std::vector<int> members;
  std::vector<double> values;
  for (int k = 0; k < size; k++) {
    const double x = plane.x_min() + prng.next_double() * (plane.x_max() - plane.x_min());
    const double y = plane.y_min() + prng.next_double() * (plane.y_max() - plane.y_min());
    const int member = plane.add(x, y);
    plane.probe(member);
    members.push_back(member);
    values.push_back(value(surface, x, y));
  }
  record(chart, t, 0, values);

  for (int generation = 1; generation <= generations; generation++) {
    t.set("generation", generation);
    for (int target = 0; target < size; target++) {
      if (generation > detailed) t.pause();  // the steps below still happen, but are no longer recorded
      plane.mark(members[target], "active");
      const auto [base, first, second] = pick_donors(prng, size, target);

      // Mutation: start from one donor and add a scaled copy of the step between the other two.
      const double base_x = plane.x(members[base]);
      const double base_y = plane.y(members[base]);
      const double first_x = plane.x(members[first]);
      const double first_y = plane.y(members[first]);
      const double second_x = plane.x(members[second]);
      const double second_y = plane.y(members[second]);
      const double mutant_x = base_x + weight * (first_x - second_x);
      const double mutant_y = base_y + weight * (first_y - second_y);
      plane.path("difference", {{second_x, second_y}, {first_x, first_y}});
      plane.path("mutation", {{base_x, base_y}, {mutant_x, mutant_y}}, false, "active");

      // Crossover: the trial takes each coordinate from the mutant with probability
      // `crossover`, and otherwise from the target. One coordinate, chosen at random,
      // always comes from the mutant, so the trial is never a copy of the target.
      const int forced = prng.next_int(2);
      const double chance_x = prng.next_double();
      const double chance_y = prng.next_double();
      double trial_x = forced == 0 || chance_x < crossover ? mutant_x : plane.x(members[target]);
      double trial_y = forced == 1 || chance_y < crossover ? mutant_y : plane.y(members[target]);
      // A trial that would leave the map is held at its edge.
      trial_x = std::min(std::max(trial_x, plane.x_min()), plane.x_max());
      trial_y = std::min(std::max(trial_y, plane.y_min()), plane.y_max());
      const int trial = plane.add(trial_x, trial_y, "trial");
      plane.probe(trial);
      const double trial_value = value(surface, trial_x, trial_y);
      plane.remove(trial);
      plane.mark(members[target], "idle");
      t.resume();

      // Selection: the target moves to the trial's position if that is at least as good.
      if (trial_value <= values[target]) {
        plane.move(members[target], trial_x, trial_y);
        values[target] = trial_value;
      }
    }

    if (generation == std::min(detailed, generations)) {
      plane.path("difference", {});
      plane.path("mutation", {});
      if (generations > detailed) {
        t.note("Later generations repeat these steps. From here on only the members that move are shown");
      }
    }
    record(chart, t, generation, values);
  }

  const int best = lowest(values);
  plane.mark(members[best], "path");
  return {plane.x(members[best]), plane.y(members[best])};
}

void run(const Json& input, Tracer& t) {
  const Json& shape = input["surface"];
  const Surface surface{shape[0].as_double(), shape[1].as_double(), shape[2].as_double(),
                        shape[3].as_double(), shape[4].as_double(), shape[5].as_double()};
  TracedPlane plane = t.plane("landscape", input["plane"]);
  plane.set_field(41, 41, [&](double x, double y) { return value(surface, x, y); });
  t.note("Lower is better: the population is looking for the lowest ground");
  TracedPlot chart = t.plot("value", {"best", "mean"}, "generation", "value");
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  differential_evolution(plane, chart, t, surface, static_cast<int>(input["population"].as_int()),
                         static_cast<int>(input["generations"].as_int()), input["weight"].as_double(),
                         input["crossover"].as_double(), static_cast<int>(input["detailed_generations"].as_int()),
                         prng);
}

ALGOVIZ_TOPIC("optimization/differential-evolution", run)

}  // namespace

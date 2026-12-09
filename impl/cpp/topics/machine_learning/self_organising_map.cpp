// Self-organising map: a chain of units on the plane, each pulled towards the samples it wins and dragging its neighbours along.
//
// The units are numbered along the chain. For each sample, the unit closest to it (the winner, or best
// matching unit) moves part of the way towards it, and so do the units near the winner along the chain,
// by less the further along they are. The neighbourhood and the step size both shrink as training goes on:
// first the chain as a whole unfolds over the data, then each unit settles on its own patch.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The index of the unit closest to the sample; the earliest one if several are equally close.
int winner(const TracedPlane& plane, const std::vector<int>& units, int sample) {
  int best = 0;
  double best_distance = 0.0;
  for (int u = 0; u < static_cast<int>(units.size()); u++) {
    const double dx = plane.x(units[u]) - plane.x(sample);
    const double dy = plane.y(units[u]) - plane.y(sample);
    const double distance = dx * dx + dy * dy;  // squared: the order is the same and no square root is needed
    if (u == 0 || distance < best_distance) {
      best = u;
      best_distance = distance;
    }
  }
  return best;
}

std::vector<std::pair<double, double>> chain(const TracedPlane& plane, const std::vector<int>& units) {
  std::vector<std::pair<double, double>> positions;
  for (int unit : units) positions.emplace_back(plane.x(unit), plane.y(unit));
  return positions;
}

// Present `steps` random samples. Rate and neighbourhood width go from their first value to their second.
void train(TracedPlane& plane, Tracer& t, const std::vector<int>& units, const std::vector<int>& samples, int steps,
           const double rate[2], const double width[2], Prng& prng) {
  const int count = static_cast<int>(units.size());
  int reach = -1;
  for (int step = 0; step < steps; step++) {
    const double progress = static_cast<double>(step) / steps;
    const double learning_rate = rate[0] + (rate[1] - rate[0]) * progress;
    const double sigma = width[0] + (width[1] - width[0]) * progress;
    // Units more than two widths along the chain from the winner are left alone.
    int limit = 0;
    while ((limit + 1) * (limit + 1) <= 4.0 * sigma * sigma && limit + 1 < count) limit++;
    if (limit != reach) {
      reach = limit;
      t.set("neighbourhood", reach);
    }

    const int sample = samples[static_cast<std::size_t>(prng.next_int(static_cast<int>(samples.size())))];
    const int best = winner(plane, units, sample);
    plane.pair(sample, units[best]);
    for (int u = std::max(0, best - reach); u < std::min(count, best + reach + 1); u++) {
      const int d = u - best;
      const double pull = learning_rate * fmath::exp(-(d * d) / (2.0 * sigma * sigma));
      const double x = plane.x(units[u]);
      const double y = plane.y(units[u]);
      plane.move(units[u], x + pull * (plane.x(sample) - x), y + pull * (plane.y(sample) - y));
    }
    plane.path("chain", chain(plane, units));
  }
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("data", input["plane"]);
  std::vector<int> samples;
  for (const Json& sample : input["samples"].as_array()) samples.push_back(plane.add(sample[0].as_double(), sample[1].as_double()));
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));

  // The units start in a small random cluster in the middle of the plane.
  const double centre_x = (plane.x_min() + plane.x_max()) / 2.0;
  const double centre_y = (plane.y_min() + plane.y_max()) / 2.0;
  const double spread = (plane.x_max() - plane.x_min()) / 10.0;
  std::vector<int> units;
  for (int u = 0; u < input["units"].as_int(); u++) {
    const double x = centre_x + (prng.next_double() - 0.5) * spread;
    const double y = centre_y + (prng.next_double() - 0.5) * spread;
    const int unit = plane.add(x, y, std::to_string(u + 1), "diamond");
    plane.group(unit, 0);
    units.push_back(unit);
  }
  plane.path("chain", chain(plane, units));
  const double rate[2] = {input["rate"][0].as_double(), input["rate"][1].as_double()};
  const double width[2] = {input["width"][0].as_double(), input["width"][1].as_double()};
  train(plane, t, units, samples, static_cast<int>(input["steps"].as_int()), rate, width, prng);
}

ALGOVIZ_TOPIC("machine-learning/self-organising-map", run)

}  // namespace

// Particle filter: locate a robot in a corridor by keeping many guesses, weighting them by what it senses and resampling.
//
// The robot knows the map, where the doors are, but not where it starts. Each particle is a guess at its
// position. Every step repeats three things. Move: each particle moves as the robot says it moved, plus some
// random slip. Weight: the robot measures its distance to the nearest door, and each particle is weighted by
// how likely that reading would be if the robot stood where the particle is. Resample: a new set of particles
// is drawn from the old, each chosen with probability proportional to its weight, so unlikely guesses die out
// and likely ones multiply.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The distance from x to the closest door.
double nearest_door(const std::vector<double>& doors, double x) {
  double best = -1.0;
  for (double door : doors) {
    const double d = door > x ? door - x : x - door;
    if (best < 0.0 || d < best) best = d;
  }
  return best;
}

// How likely the reading is from position x: a bell curve around the true distance to the nearest door.
double likelihood(const std::vector<double>& doors, double x, double reading, double noise) {
  const double error = reading - nearest_door(doors, x);
  return fmath::exp(-(error * error) / (2.0 * noise * noise));
}

// Systematic resampling: n evenly spaced pointers, one random offset, walked along the running total of weights.
std::vector<int> resample(const std::vector<double>& weights, Prng& prng) {
  const int n = static_cast<int>(weights.size());
  double total = 0.0;
  for (double w : weights) total += w;
  const double step = total / n;
  double pointer = prng.next_double() * step;
  std::vector<int> chosen;
  double running = weights[0];
  int i = 0;
  for (int k = 0; k < n; k++) {
    while (pointer > running && i < n - 1) {
      i++;
      running += weights[static_cast<std::size_t>(i)];
    }
    chosen.push_back(i);
    pointer += step;
  }
  return chosen;
}

void run(const Json& input, Tracer& t) {
  t.legend("target", "Robot");
  t.legend("path", "Door");
  TracedPlane plane = t.plane("corridor", input["plane"]);
  const double length = plane.x_max();
  std::vector<double> doors;
  for (const Json& door : input["doors"].as_array()) doors.push_back(door.as_double());
  for (std::size_t d = 0; d < doors.size(); d++) {
    plane.path("door " + std::to_string(d + 1), {{doors[d], 0.0}, {doors[d], plane.y_max()}}, false, "path");
  }
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const int count = static_cast<int>(input["particles"].as_int());
  const double noise = input["sensor_noise"].as_double();
  const double slip = input["motion_noise"].as_double();
  const bool resampling = input["resample"].as_bool();

  // With no idea where the robot is, the particles start spread evenly along the corridor, all equally likely.
  // A particle's height on the picture is its weight, as a fraction of the heaviest one's.
  std::vector<double> xs;
  std::vector<double> weights;
  std::vector<int> particles;
  for (int k = 0; k < count; k++) {
    const double x = (k + 0.5) * length / count;
    xs.push_back(x);
    weights.push_back(1.0);
    particles.push_back(plane.add(x, 1.0));
  }
  double robot_x = input["start"].as_double();
  const int robot = plane.add(robot_x, 0.0, "robot", "diamond");
  plane.mark(robot, "target");
  if (!resampling) t.note("Without resampling the particles never move to where the evidence points; only their weights change");

  const Json::Array& moves = input["moves"].as_array();
  for (int step = 1; step <= static_cast<int>(moves.size()); step++) {
    t.set("step", step);
    // Move: the robot moves, and every particle makes the same move with its own random slip.
    const double move = moves[static_cast<std::size_t>(step - 1)].as_double();
    robot_x = robot_x + move;
    plane.move(robot, robot_x, 0.0);
    for (int k = 0; k < count; k++) {
      const double slip_k = prng.next_gaussian() * slip;
      const double x = std::min(std::max(xs[k] + move + slip_k, 0.0), length);
      xs[k] = x;
      plane.move(particles[k], x, weights[k]);
    }

    // Weight: the robot reads its distance to the nearest door, with noise, and each weight is
    // multiplied by how well its particle explains the reading.
    const double error = prng.next_gaussian() * noise;
    const double reading = std::max(nearest_door(doors, robot_x) + error, 0.0);
    t.set("reading", reading);
    double heaviest = 0.0;
    for (int k = 0; k < count; k++) {
      weights[k] = weights[k] * likelihood(doors, xs[k], reading, noise);
      if (weights[k] > heaviest) heaviest = weights[k];
    }
    if (heaviest == 0.0) {
      t.note("No particle explains the reading at all; the weights are reset to equal");
      heaviest = 1.0;
      weights.assign(static_cast<std::size_t>(count), 1.0);
    }
    double total = 0.0;
    double squares = 0.0;
    double estimate = 0.0;
    for (int k = 0; k < count; k++) {
      weights[k] = weights[k] / heaviest;  // only the ratios matter; this keeps them from underflowing
      plane.move(particles[k], xs[k], weights[k]);
      total += weights[k];
      squares += weights[k] * weights[k];
      estimate += weights[k] * xs[k];
    }
    t.set("estimate", estimate / total);
    t.set("effective particles", total * total / squares);

    // Resample: draw a new generation in proportion to the weights; they all weigh the same again.
    if (resampling) {
      const std::vector<int> chosen = resample(weights, prng);
      std::vector<double> next;
      for (int i : chosen) next.push_back(xs[static_cast<std::size_t>(i)]);
      xs = next;
      weights.assign(static_cast<std::size_t>(count), 1.0);
      for (int k = 0; k < count; k++) plane.move(particles[k], xs[k], 1.0);
    }
  }
}

ALGOVIZ_TOPIC("machine-learning/particle-filter", run)

}  // namespace

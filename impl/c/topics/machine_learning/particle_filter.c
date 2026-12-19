// Particle filter: locate a robot in a corridor by keeping many guesses, weighting them by what it senses and resampling.
//
// The robot knows the map, where the doors are, but not where it starts. Each particle is a guess at its
// position. Every step repeats three things. Move: each particle moves as the robot says it moved, plus some
// random slip. Weight: the robot measures its distance to the nearest door, and each particle is weighted by
// how likely that reading would be if the robot stood where the particle is. Resample: a new set of particles
// is drawn from the old, each chosen with probability proportional to its weight, so unlikely guesses die out
// and likely ones multiply.
#include "algoviz/topic.h"

// The distance from x to the closest door.
static double nearest_door(const double *doors, int ndoors, double x) {
  double best = -1.0;
  for (int k = 0; k < ndoors; k++) {
    const double door = doors[k];
    const double d = door > x ? door - x : x - door;
    if (best < 0.0 || d < best) best = d;
  }
  return best;
}

// How likely the reading is from position x: a bell curve around the true distance to the nearest door.
static double likelihood(const double *doors, int ndoors, double x, double reading, double noise) {
  const double error = reading - nearest_door(doors, ndoors, x);
  return av_exp(-(error * error) / (2.0 * noise * noise));
}

// Systematic resampling: n evenly spaced pointers, one random offset, walked along the running total of weights.
static int *resample(const double *weights, int n, AvPrng *prng) {
  double total = 0.0;
  for (int k = 0; k < n; k++) total += weights[k];
  const double step = total / n;
  double pointer = av_prng_next_double(prng) * step;
  int *chosen = AV_NEW(int, n);
  double running = weights[0];
  int i = 0;
  for (int k = 0; k < n; k++) {
    while (pointer > running && i < n - 1) {
      i++;
      running += weights[i];
    }
    chosen[k] = i;
    pointer += step;
  }
  return chosen;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Robot");
  av_legend(t, "path", "Door");
  AvPlane *plane = av_plane(t, "corridor", av_get(input, "plane"));
  const double length = av_plane_x_max(plane);
  const int ndoors = av_len(av_get(input, "doors"));
  const double *doors = av_as_reals(av_get(input, "doors"));
  for (int d = 0; d < ndoors; d++) {
    const double xy[] = {doors[d], 0.0, doors[d], av_plane_y_max(plane)};
    av_plane_path(plane, av_format("door %d", d + 1), xy, 2, false, "path");
  }
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const int count = (int)av_get_int(input, "particles");
  const double noise = av_get_real(input, "sensor_noise");
  const double slip = av_get_real(input, "motion_noise");
  const bool resampling = av_get_bool(input, "resample");

  // With no idea where the robot is, the particles start spread evenly along the corridor, all equally likely.
  // A particle's height on the picture is its weight, as a fraction of the heaviest one's.
  double *xs = AV_NEW(double, count);
  double *weights = AV_NEW(double, count);
  int *particles = AV_NEW(int, count);
  for (int k = 0; k < count; k++) {
    const double x = (k + 0.5) * length / count;
    xs[k] = x;
    weights[k] = 1.0;
    particles[k] = av_plane_add(plane, x, 1.0);
  }
  double robot_x = av_get_real(input, "start");
  const int robot = av_plane_add_labelled(plane, robot_x, 0.0, "robot", "diamond");
  av_plane_mark(plane, robot, "target");
  if (!resampling) av_note(t, "Without resampling the particles never move to where the evidence points; only their weights change");

  const AvJson *moves = av_get(input, "moves");
  for (int step = 1; step <= av_len(moves); step++) {
    av_set(t, "step", av_int(step));
    // Move: the robot moves, and every particle makes the same move with its own random slip.
    const double move = av_at_real(moves, step - 1);
    robot_x = robot_x + move;
    av_plane_move(plane, robot, robot_x, 0.0);
    for (int k = 0; k < count; k++) {
      const double slip_k = av_prng_next_gaussian(&prng) * slip;
      const double x = fmin(fmax(xs[k] + move + slip_k, 0.0), length);
      xs[k] = x;
      av_plane_move(plane, particles[k], x, weights[k]);
    }

    // Weight: the robot reads its distance to the nearest door, with noise, and each weight is
    // multiplied by how well its particle explains the reading.
    const double error = av_prng_next_gaussian(&prng) * noise;
    const double reading = fmax(nearest_door(doors, ndoors, robot_x) + error, 0.0);
    av_set(t, "reading", av_real(reading));
    double heaviest = 0.0;
    for (int k = 0; k < count; k++) {
      weights[k] = weights[k] * likelihood(doors, ndoors, xs[k], reading, noise);
      if (weights[k] > heaviest) heaviest = weights[k];
    }
    if (heaviest == 0.0) {
      av_note(t, "No particle explains the reading at all; the weights are reset to equal");
      heaviest = 1.0;
      for (int k = 0; k < count; k++) weights[k] = 1.0;
    }
    double total = 0.0;
    double squares = 0.0;
    double estimate = 0.0;
    for (int k = 0; k < count; k++) {
      weights[k] = weights[k] / heaviest;  // only the ratios matter; this keeps them from underflowing
      av_plane_move(plane, particles[k], xs[k], weights[k]);
      total += weights[k];
      squares += weights[k] * weights[k];
      estimate += weights[k] * xs[k];
    }
    av_set(t, "estimate", av_real(estimate / total));
    av_set(t, "effective particles", av_real(total * total / squares));

    // Resample: draw a new generation in proportion to the weights; they all weigh the same again.
    if (resampling) {
      const int *chosen = resample(weights, count, &prng);
      double *next = AV_NEW(double, count);
      for (int k = 0; k < count; k++) next[k] = xs[chosen[k]];
      xs = next;
      for (int k = 0; k < count; k++) weights[k] = 1.0;
      for (int k = 0; k < count; k++) av_plane_move(plane, particles[k], xs[k], 1.0);
    }
  }
}

ALGOVIZ_TOPIC("machine-learning/particle-filter", run);

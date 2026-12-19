// Differential evolution (DE/rand/1/bin): move a population downhill by the differences between members.
#include <math.h>

#include "algoviz/topic.h"

// A surface. With dx and dy measured from (cx, cy),
// f = a·dx² + b·dy² + ripple·(2 − cos(frequency·dx) − cos(frequency·dy)).
// It is a bowl with its lowest point, 0, at (cx, cy); a positive ripple adds a grid of dips to it.
typedef struct {
  double cx, cy, a, b, ripple, frequency;
} Surface;

// The function to minimise. Lower is better.
static double value(const Surface *surface, double x, double y) {
  const double dx = x - surface->cx;
  const double dy = y - surface->cy;
  const double bowl = surface->a * dx * dx + surface->b * dy * dy;
  const double dips = 2.0 - av_cos(surface->frequency * dx) - av_cos(surface->frequency * dy);
  return bowl + surface->ripple * dips;
}

// The surface as a field over the plane.
static double field(void *context, double x, double y) { return value(context, x, y); }

// Three different members of the population, none of them the target.
static void pick_donors(AvPrng *prng, int size, int target, int donors[3]) {
  int count = 0;
  while (count < 3) {
    const int candidate = av_prng_next_int(prng, size);
    bool seen = false;
    for (int k = 0; k < count; k++) {
      if (donors[k] == candidate) seen = true;
    }
    if (candidate != target && !seen) {
      donors[count++] = candidate;
    }
  }
}

// The index of the smallest value; the earliest one if several are equal.
static int lowest(const double *values, int n) {
  int best = 0;
  for (int i = 1; i < n; i++) {
    if (values[i] < values[best]) best = i;
  }
  return best;
}

// Add this generation's best and mean value to the chart.
static void record(AvPlot *chart, AvTracer *t, int generation, const double *values, int n) {
  double total = 0.0;
  for (int k = 0; k < n; k++) total += values[k];
  const double best = values[lowest(values, n)];
  av_plot_add(chart, "best", generation, best);
  av_plot_add(chart, "mean", generation, total / (double)n);
  av_set(t, "best value", av_real(best));
}

// Find the best position. The population needs at least four members.
//
// A member that is replaced moves at once, so later trials in the same generation already use it.
// The first `detailed` generations are traced step by step; after that only the moves are.
static void differential_evolution(AvPlane *plane, AvPlot *chart, AvTracer *t, const Surface *surface, int size,
                                   int generations, double weight, double crossover, int detailed, AvPrng *prng) {
  int *members = AV_NEW(int, size);
  double *values = AV_NEW(double, size);
  for (int k = 0; k < size; k++) {
    const double x = av_plane_x_min(plane) + av_prng_next_double(prng) * (av_plane_x_max(plane) - av_plane_x_min(plane));
    const double y = av_plane_y_min(plane) + av_prng_next_double(prng) * (av_plane_y_max(plane) - av_plane_y_min(plane));
    const int member = av_plane_add(plane, x, y);
    av_plane_probe(plane, member);
    members[k] = member;
    values[k] = value(surface, x, y);
  }
  record(chart, t, 0, values, size);

  for (int generation = 1; generation <= generations; generation++) {
    av_set(t, "generation", av_int(generation));
    for (int target = 0; target < size; target++) {
      if (generation > detailed) av_pause(t);  // the steps below still happen, but are no longer recorded
      av_plane_mark(plane, members[target], "active");
      int donors[3];
      pick_donors(prng, size, target, donors);
      const int base = donors[0], first = donors[1], second = donors[2];

      // Mutation: start from one donor and add a scaled copy of the step between the other two.
      const double base_x = av_plane_x(plane, members[base]);
      const double base_y = av_plane_y(plane, members[base]);
      const double first_x = av_plane_x(plane, members[first]);
      const double first_y = av_plane_y(plane, members[first]);
      const double second_x = av_plane_x(plane, members[second]);
      const double second_y = av_plane_y(plane, members[second]);
      const double mutant_x = base_x + weight * (first_x - second_x);
      const double mutant_y = base_y + weight * (first_y - second_y);
      av_plane_path(plane, "difference", ((double[]){second_x, second_y, first_x, first_y}), 2, false, NULL);
      av_plane_path(plane, "mutation", ((double[]){base_x, base_y, mutant_x, mutant_y}), 2, false, "active");

      // Crossover: the trial takes each coordinate from the mutant with probability
      // `crossover`, and otherwise from the target. One coordinate, chosen at random,
      // always comes from the mutant, so the trial is never a copy of the target.
      const int forced = av_prng_next_int(prng, 2);
      const double chance_x = av_prng_next_double(prng);
      const double chance_y = av_prng_next_double(prng);
      double trial_x = forced == 0 || chance_x < crossover ? mutant_x : av_plane_x(plane, members[target]);
      double trial_y = forced == 1 || chance_y < crossover ? mutant_y : av_plane_y(plane, members[target]);
      // A trial that would leave the map is held at its edge.
      trial_x = fmin(fmax(trial_x, av_plane_x_min(plane)), av_plane_x_max(plane));
      trial_y = fmin(fmax(trial_y, av_plane_y_min(plane)), av_plane_y_max(plane));
      const int trial = av_plane_add_labelled(plane, trial_x, trial_y, "trial", "dot");
      av_plane_probe(plane, trial);
      const double trial_value = value(surface, trial_x, trial_y);
      av_plane_remove(plane, trial);
      av_plane_mark(plane, members[target], "idle");
      av_resume(t);

      // Selection: the target moves to the trial's position if that is at least as good.
      if (trial_value <= values[target]) {
        av_plane_move(plane, members[target], trial_x, trial_y);
        values[target] = trial_value;
      }
    }

    if (generation == (detailed < generations ? detailed : generations)) {
      av_plane_path(plane, "difference", NULL, 0, false, NULL);
      av_plane_path(plane, "mutation", NULL, 0, false, NULL);
      if (generations > detailed) {
        av_note(t, "Later generations repeat these steps. From here on only the members that move are shown");
      }
    }
    record(chart, t, generation, values, size);
  }

  const int best = lowest(values, size);
  av_plane_mark(plane, members[best], "path");
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *shape = av_get(input, "surface");
  const Surface surface = {av_at_real(shape, 0), av_at_real(shape, 1), av_at_real(shape, 2),
                           av_at_real(shape, 3), av_at_real(shape, 4), av_at_real(shape, 5)};
  AvPlane *plane = av_plane(t, "landscape", av_get(input, "plane"));
  av_plane_field(plane, 41, 41, field, (void *)&surface, false);
  av_note(t, "Lower is better: the population is looking for the lowest ground");
  const char *series[] = {"best", "mean"};
  AvPlot *chart = av_plot(t, "value", series, 2, "generation", "value");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  differential_evolution(plane, chart, t, &surface, (int)av_get_int(input, "population"),
                         (int)av_get_int(input, "generations"), av_get_real(input, "weight"),
                         av_get_real(input, "crossover"), (int)av_get_int(input, "detailed_generations"), &prng);
}

ALGOVIZ_TOPIC("optimization/differential-evolution", run);

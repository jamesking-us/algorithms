// Hamiltonian Monte Carlo: draw samples from a density by sliding across it like a frictionless puck.
//
// The density p(q) becomes a landscape of height U(q) = -log p(q). Each step gives the puck a random push (a momentum
// drawn from a normal distribution), follows its motion for L leapfrog steps of size eps, and accepts the end point
// with probability exp(H_start - H_end), where H = U(q) + |momentum|^2 / 2 is the total energy. Exact motion keeps H
// fixed, so almost every proposal is accepted however far it travels; the leapfrog's error decides the rest. A
// random-walk Metropolis-Hastings chain runs on the same density for comparison.
#include "algoviz/topic.h"

// -log of an unnormalised density on the plane, and its gradient.
typedef struct {
  bool banana;
  double rho, bend, width;
} Target;

static Target new_target(const AvJson *spec) {
  const bool banana = strcmp(av_get_str(spec, "kind"), "banana") == 0;
  return (Target){banana, banana ? 0.0 : av_get_real(spec, "rho"), banana ? av_get_real(spec, "bend") : 0.0,
                  banana ? av_get_real(spec, "width") : 1.0};
}

// U(x, y). A correlated normal: (x² - 2ρxy + y²) / (2(1 - ρ²)). A banana: x²/2 + (y - b(x² - 1))² / (2w²).
static double energy(const Target *target, double x, double y) {
  if (target->banana) {
    const double bent = y - target->bend * (x * x - 1.0);
    return x * x / 2.0 + bent * bent / (2.0 * target->width * target->width);
  }
  return (x * x - 2.0 * target->rho * x * y + y * y) / (2.0 * (1.0 - target->rho * target->rho));
}

static void gradient(const Target *target, double x, double y, double *gx, double *gy) {
  if (target->banana) {
    const double bent = (y - target->bend * (x * x - 1.0)) / (target->width * target->width);
    *gx = x - 2.0 * target->bend * x * bent;
    *gy = bent;
    return;
  }
  const double scale = 1.0 - target->rho * target->rho;
  *gx = (x - target->rho * y) / scale;
  *gy = (y - target->rho * x) / scale;
}

static double density(void *context, double x, double y) {
  const Target *target = context;
  return av_exp(-energy(target, x, y));
}

// A half step of momentum, then alternating full steps of position and momentum, then a last half step.
// Writes the positions visited into path as x0, y0, x1, y1, ... (steps + 1 of them); px and py end as the final
// momentum.
static void leapfrog(const Target *target, double x, double y, double *px, double *py, double eps, int steps,
                     double *path) {
  path[0] = x;
  path[1] = y;
  double sx;
  double sy;
  gradient(target, x, y, &sx, &sy);
  *px -= eps / 2.0 * sx;
  *py -= eps / 2.0 * sy;
  for (int step = 0; step < steps; step++) {
    x += eps * *px;
    y += eps * *py;
    path[2 * (step + 1)] = x;
    path[2 * (step + 1) + 1] = y;
    gradient(target, x, y, &sx, &sy);
    if (step < steps - 1) {
      *px -= eps * sx;
      *py -= eps * sy;
    }
  }
  *px -= eps / 2.0 * sx;
  *py -= eps / 2.0 * sy;
}

// Accept with probability min(1, exp(log_ratio)). A uniform number is drawn every time, accepted or not.
static bool accepted(AvPrng *prng, double log_ratio) {
  const double u = av_prng_next_double(prng);
  return log_ratio >= 0.0 || u < av_exp(log_ratio);
}

// Newton's method for the square root: the same steps in every language.
static double square_root(double x) {
  if (x <= 0.0) return 0.0;
  double guess = x > 1.0 ? x : 1.0;
  for (int n = 0; n < 80; n++) {
    const double better = 0.5 * (guess + x / guess);
    if (better >= guess) break;
    guess = better;
  }
  return guess;
}

// The average distance from one sample to the next; a rejection counts as a jump of zero.
static double mean_jump(const double *xs, const double *ys, int count) {
  double total = 0.0;
  for (int k = 1; k < count; k++) {
    const double dx = xs[k] - xs[k - 1];
    const double dy = ys[k] - ys[k - 1];
    total += square_root(dx * dx + dy * dy);
  }
  return total / (double)(count - 1);
}

// The correlation between each sample's x and the next one's: near 1 means the chain barely moves.
static double lag_one(const double *values, int count) {
  double mean = 0.0;
  for (int k = 0; k < count; k++) mean += values[k];
  mean /= (double)count;
  double top = 0.0;
  double bottom = 0.0;
  for (int k = 0; k < count; k++) {
    bottom += (values[k] - mean) * (values[k] - mean);
    if (k > 0) top += (values[k] - mean) * (values[k - 1] - mean);
  }
  return bottom > 0.0 ? top / bottom : 1.0;
}

// A non-negative number as text with one decimal, the same in every language.
static const char *one_place(double x) {
  const int tenths = (int)(x * 10.0 + 0.5);
  return av_format("%d.%d", tenths / 10, tenths % 10);
}

static void run(const AvJson *input, AvTracer *t) {
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  Target target = new_target(av_get(input, "target"));
  const double eps = av_get_real(input, "eps");
  const int steps = (int)av_get_int(input, "steps");
  const double walk = av_get_real(input, "walk");
  const int samples = (int)av_get_int(input, "samples");
  av_legend(t, "path", "Accepted trajectory");
  av_legend(t, "rejected", "Rejected trajectory");

  AvPlane *plane = av_plane(t, "target density", av_get(input, "plane"));
  av_plane_field(plane, 31, 31, density, &target, false);
  static const char *const series[] = {"HMC", "random walk"};
  AvPlot *chart = av_plot(t, "x of each sample", series, 2, "sample", "x");
  const double start_x = av_at_real(av_get(input, "start"), 0);
  const double start_y = av_at_real(av_get(input, "start"), 1);
  double *hx = AV_NEW(double, samples + 1);
  double *hy = AV_NEW(double, samples + 1);
  double *wx = AV_NEW(double, samples + 1);
  double *wy = AV_NEW(double, samples + 1);
  hx[0] = start_x;
  hy[0] = start_y;
  wx[0] = start_x;
  wy[0] = start_y;
  int length = 1;  // samples so far in each chain
  const int first = av_plane_add(plane, start_x, start_y);
  av_plane_group(plane, first, 0);
  int hmc_accepted = 0;
  int walk_accepted = 0;
  double worst = 0.0;
  av_set(t, "step size", av_real(eps));
  av_set(t, "leapfrog steps", av_int(steps));
  double *path = AV_NEW(double, 2 * (steps + 1));
  for (int n = 1; n <= samples; n++) {
    // HMC: a random push, a simulated slide, then accept or reject the end of the slide.
    double x = hx[length - 1];
    double y = hy[length - 1];
    double px = av_prng_next_gaussian(&prng);
    double py = av_prng_next_gaussian(&prng);
    const double start = energy(&target, x, y) + (px * px + py * py) / 2.0;
    leapfrog(&target, x, y, &px, &py, eps, steps, path);
    const double end_x = path[2 * steps];
    const double end_y = path[2 * steps + 1];
    const double end = energy(&target, end_x, end_y) + (px * px + py * py) / 2.0;
    const double error = end - start;
    av_set(t, "energy error", av_real(error));
    if ((error >= 0.0 ? error : -error) > (worst >= 0.0 ? worst : -worst)) worst = error;
    if (accepted(&prng, start - end)) {
      av_plane_path(plane, "trajectory", path, steps + 1, false, "path");
      const int point = av_plane_add(plane, end_x, end_y);
      av_plane_group(plane, point, 0);
      hx[length] = end_x;
      hy[length] = end_y;
      hmc_accepted++;
    } else {
      av_plane_path(plane, "trajectory", path, steps + 1, false, "rejected");
      hx[length] = x;
      hy[length] = y;
    }
    av_plot_add(chart, "HMC", n, hx[length]);

    // Random-walk Metropolis-Hastings: a small random step, kept with probability p(new) / p(old).
    x = wx[length - 1];
    y = wy[length - 1];
    const double dx = av_prng_next_gaussian(&prng);
    const double dy = av_prng_next_gaussian(&prng);
    const double new_x = x + walk * dx;
    const double new_y = y + walk * dy;
    if (accepted(&prng, energy(&target, x, y) - energy(&target, new_x, new_y))) {
      const int point = av_plane_add_labelled(plane, new_x, new_y, NULL, "diamond");
      av_plane_group(plane, point, 1);
      wx[length] = new_x;
      wy[length] = new_y;
      walk_accepted++;
    } else {
      wx[length] = x;
      wy[length] = y;
    }
    av_plot_add(chart, "random walk", n, wx[length]);
    length++;
  }

  static const char *const chains[] = {"HMC", "random walk"};
  static const char *const columns[] = {"accepted %", "mean jump", "lag-1 correlation of x"};
  AvGrid *table = av_table(t, "chains", chains, 2, columns, 3);
  av_grid_set(table, 0, 0, 100 * hmc_accepted / samples);
  av_grid_set(table, 1, 0, 100 * walk_accepted / samples);
  const double hmc_jump = mean_jump(hx, hy, length);
  const double walk_jump = mean_jump(wx, wy, length);
  av_grid_set_real(table, 0, 1, hmc_jump);
  av_grid_set_real(table, 1, 1, walk_jump);
  av_grid_set_real(table, 0, 2, lag_one(hx, length));
  av_grid_set_real(table, 1, 2, lag_one(wx, length));
  av_set(t, "largest energy error", av_real(worst));
  if (hmc_accepted * 2 < samples) {
    av_notef(t,
             "Only %d of %d trajectories accepted: with steps this large the leapfrog does not keep the energy, the "
             "error grows, and exp(H_start - H_end) is tiny",
             hmc_accepted, samples);
  } else if (walk_jump == 0.0) {
    av_note(t, "Every random-walk proposal was rejected: that chain never left its starting point");
  } else if (hmc_jump > 2.0 * walk_jump) {
    av_notef(t,
             "Each HMC sample costs %d gradient evaluations but moves on average %s times as far as a random-walk "
             "step",
             steps, one_place(hmc_jump / walk_jump));
  } else {
    av_notef(t,
             "With L = %d the slide is too short to go anywhere: HMC moves barely further than the random walk, and "
             "its samples stay strongly correlated",
             steps);
  }
}

ALGOVIZ_TOPIC("machine-learning/hamiltonian-monte-carlo", run);

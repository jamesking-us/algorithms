// Metropolis-Hastings: draw samples from a distribution known only up to a constant, by a random walk that accepts or rejects each step.
//
// From the current point x, propose a point x' a random step away. If the target density is higher there,
// move. If it is lower, move only with probability density(x') / density(x), and otherwise stay at x and count
// x again. The constant that would make the density integrate to 1 cancels in that ratio, so it is never
// needed. In the long run the walk spends time in each region in proportion to the density there, so a
// histogram of the points it visits takes the target's shape.
#include "algoviz/topic.h"

typedef struct {
  double centre;
  double width;
  double height;
} Bump;

// The target, up to a constant: a sum of bell curves, each given as [centre, width, height].
static double density(const Bump *bumps, int nbumps, double x) {
  double total = 0.0;
  for (int k = 0; k < nbumps; k++) {
    const double d = (x - bumps[k].centre) / bumps[k].width;
    total += bumps[k].height * av_exp(-0.5 * d * d);
  }
  return total;
}

// The histogram bar that x falls in, or -1 if it is off the chart.
static int bin_of(const AvPlane *plane, int bins, double x) {
  if (x < av_plane_x_min(plane) || x >= av_plane_x_max(plane)) return -1;
  const int b = (int)((x - av_plane_x_min(plane)) / (av_plane_x_max(plane) - av_plane_x_min(plane)) * bins);
  return b < bins - 1 ? b : bins - 1;
}

typedef struct {
  AvTracer *t;
  AvPlane *plane;
  AvArray *histogram;
  AvPlot *chart;
} Views;

// Run the chain for `steps` steps. The first `shown` are drawn one by one, then a summary every `every` steps.
static void sample(const Bump *bumps, int nbumps, const Views *views, double start, double step_size, int steps,
                   int shown, int every, AvPrng *prng) {
  AvTracer *t = views->t;
  AvPlane *plane = views->plane;
  AvArray *histogram = views->histogram;
  const int bins = av_array_size(histogram);
  int *counts = AV_NEW(int, bins);
  double x = start;
  double p = density(bumps, nbumps, x);
  const int current = av_plane_add_labelled(plane, x, p, "x", "diamond");
  const int proposal = av_plane_add_labelled(plane, x, p, "proposal", "dot");
  bool flagged = false;  // whether the proposal is drawn as rejected
  int accepted = 0;
  for (int k = 1; k <= steps; k++) {
    // Propose: a random step from a bell curve centred on x, as likely in one direction as the other.
    const double candidate = x + av_prng_next_gaussian(prng) * step_size;
    const double q = density(bumps, nbumps, candidate);
    if (flagged) {
      av_plane_mark(plane, proposal, "idle");
      flagged = false;
    }
    av_plane_move(plane, proposal, candidate, q);
    // Accept if q >= p, and otherwise with probability q / p: written u * p < q, it needs no division.
    const double u = av_prng_next_double(prng);
    if (u * p < q) {
      x = candidate;
      p = q;
      accepted++;
      av_plane_move(plane, current, x, p);
    } else {
      av_plane_mark(plane, proposal, "rejected");
      flagged = true;
    }
    // Either way the chain is now at x, and x is counted once more.
    const int b = bin_of(plane, bins, x);
    if (b >= 0) {
      counts[b]++;
      if (k <= shown) av_array_set(histogram, b, counts[b]);
    }
    if (k == shown) {
      av_plane_remove(plane, proposal);
      av_note(t, "From here on the chain runs unseen; the histogram is redrawn every few steps");
    }
    if (k >= shown && (k % every == 0 || k == shown || k == steps)) {
      av_resume(t);
      for (int i = 0; i < bins; i++) {
        if (av_array_peek(histogram, i) != counts[i]) av_array_set(histogram, i, counts[i]);
      }
      if (k > shown) av_plane_move(plane, current, x, p);
      av_set(t, "step", av_int(k));
      av_set(t, "accepted %", av_int(accepted * 100 / k));
      av_plot_add(views->chart, "acceptance", k, (double)accepted / k);
    }
    if (k >= shown) av_pause(t);  // the chain goes on, but its steps are no longer recorded
  }
  av_resume(t);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "rejected", "Rejected proposal");
  AvPlane *plane = av_plane(t, "target", av_get(input, "plane"));
  const AvJson *given = av_get(input, "bumps");
  const int nbumps = av_len(given);
  Bump *bumps = AV_NEW(Bump, nbumps);
  for (int k = 0; k < nbumps; k++) {
    const AvJson *bump = av_at(given, k);
    bumps[k] = (Bump){av_at_real(bump, 0), av_at_real(bump, 1), av_at_real(bump, 2)};
  }
  // Draw the target density as a curve.
  double curve[2 * 61];
  for (int i = 0; i < 61; i++) {
    const double x = av_plane_x_min(plane) + (av_plane_x_max(plane) - av_plane_x_min(plane)) * i / 60;
    curve[2 * i] = x;
    curve[2 * i + 1] = density(bumps, nbumps, x);
  }
  av_plane_path(plane, "density", curve, 61, false, NULL);
  const int bins = (int)av_get_int(input, "bins");
  AvArray *histogram = av_array(t, "histogram", AV_NEW(int, bins), bins);
  AvPlot *chart = av_plot(t, "acceptance", ((const char *[]){"acceptance"}), 1, "step", "fraction accepted");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const Views views = {t, plane, histogram, chart};
  sample(bumps, nbumps, &views, av_get_real(input, "start"), av_get_real(input, "step_size"),
         (int)av_get_int(input, "steps"), (int)av_get_int(input, "shown"), (int)av_get_int(input, "every"), &prng);
}

ALGOVIZ_TOPIC("machine-learning/metropolis-hastings", run);

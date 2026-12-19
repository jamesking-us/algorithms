// Simulated annealing: a random walk that always accepts a rise and, while it is hot, often accepts a drop.
#include "algoviz/topic.h"

typedef struct {
  double cx, cy, tall, wide;
} Hill;

typedef struct {
  const Hill *hills;
  int count;
} Landscape;

// The landscape: a sum of smooth hills. This is what the walker tries to raise.
static double height(const Landscape *land, double x, double y) {
  double total = 0.0;
  for (int k = 0; k < land->count; k++) {
    const Hill *hill = &land->hills[k];
    const double dx = x - hill->cx;
    const double dy = y - hill->cy;
    total += hill->tall * av_exp(-(dx * dx + dy * dy) / (2.0 * hill->wide * hill->wide));
  }
  return total;
}

// The landscape as a field over the plane.
static double field(void *context, double x, double y) { return height(context, x, y); }

// Walk for `steps` proposals, cooling after each one. Return the highest position visited.
static void simulated_annealing(AvPlane *plane, AvPlot *chart, AvTracer *t, const Landscape *land, double start_x,
                                double start_y, double spread, double temperature, double cooling, int steps,
                                AvPrng *prng, double *best_out) {
  double x = start_x;
  double y = start_y;
  double here = height(land, x, y);
  const int walker = av_plane_add_labelled(plane, x, y, "walker", "dot");
  av_plane_probe(plane, walker);
  av_plane_path(plane, "trail", ((double[]){x, y}), 1, false, NULL);
  double best_x = x;
  double best_y = y;
  double best_height = here;
  av_set(t, "best height", av_real(best_height));
  av_plot_add(chart, "height", 0, here);
  av_plot_add(chart, "heat", 0, temperature);
  int drops = 0;

  for (int step = 1; step <= steps; step++) {
    // Propose a random position near the walker, kept on the map.
    const double new_x = fmin(fmax(x + av_prng_next_gaussian(prng) * spread, av_plane_x_min(plane)), av_plane_x_max(plane));
    const double new_y = fmin(fmax(y + av_prng_next_gaussian(prng) * spread, av_plane_y_min(plane)), av_plane_y_max(plane));
    const int proposal = av_plane_add_labelled(plane, new_x, new_y, "proposal", "dot");
    av_plane_probe(plane, proposal);
    const double there = height(land, new_x, new_y);

    // A rise is always accepted. A drop is accepted with a probability that shrinks
    // as the drop gets deeper and as the temperature falls.
    bool accepted = there >= here;
    if (!accepted && av_prng_next_double(prng) < av_exp(-(here - there) / temperature)) {
      accepted = true;
      drops++;
      av_set(t, "drops accepted", av_int(drops));
    }
    if (accepted) {
      x = new_x;
      y = new_y;
      here = there;
      av_plane_move(plane, walker, x, y);
      av_plane_extend(plane, "trail", x, y);
    } else {
      av_plane_mark(plane, proposal, "rejected");
    }
    av_plane_remove(plane, proposal);

    if (here > best_height) {
      best_x = x;
      best_y = y;
      best_height = here;
      av_set(t, "best height", av_real(best_height));
    }
    temperature = temperature * cooling;
    av_plot_add(chart, "height", step, here);
    av_plot_add(chart, "heat", step, temperature);
  }

  // The answer is the best position seen, which need not be where the walker stopped.
  if (here < best_height) {
    av_note(t, "Return to the best position seen");
    av_plane_move(plane, walker, best_x, best_y);
  }
  av_plane_mark(plane, walker, "path");
  best_out[0] = best_x;
  best_out[1] = best_y;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *given = av_get(input, "hills");
  Hill *hills = AV_NEW(Hill, av_len(given));
  for (int k = 0; k < av_len(given); k++) {
    const AvJson *hill = av_at(given, k);
    hills[k] = (Hill){av_at_real(hill, 0), av_at_real(hill, 1), av_at_real(hill, 2), av_at_real(hill, 3)};
  }
  Landscape land = {hills, av_len(given)};
  AvPlane *plane = av_plane(t, "landscape", av_get(input, "plane"));
  av_plane_field(plane, 33, 33, field, &land, true);
  const char *series[] = {"height", "heat"};
  AvPlot *chart = av_plot(t, "progress", series, 2, "step", NULL);
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  double best[2];
  simulated_annealing(plane, chart, t, &land, av_at_real(av_get(input, "start"), 0), av_at_real(av_get(input, "start"), 1),
                      av_get_real(input, "spread"), av_get_real(input, "temperature"), av_get_real(input, "cooling"),
                      (int)av_get_int(input, "steps"), &prng, best);
}

ALGOVIZ_TOPIC("optimization/simulated-annealing", run);

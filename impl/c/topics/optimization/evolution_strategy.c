// The (1+1) evolution strategy: one parent, one mutated child per generation, and the better survives.
//
// The child is the parent plus Gaussian noise of standard deviation sigma, the step size. The
// step size adapts by the one-fifth success rule: after a success it grows by a factor `grow`,
// after a failure it shrinks by grow^(1/4). It settles where about one child in five succeeds:
// long steps while the way ahead is easy, short ones near the minimum.
#include "algoviz/topic.h"

#define LN10 2.302585092994046
enum { RING = 24 };  // corners of the polygon drawn for the circle of radius sigma

// A surface is [cx, cy, stretch, bend]. With dx = x − cx,
// f = dx² + stretch·(y − cy − bend·dx²)²: a round bowl when stretch is 1 and bend 0,
// a long valley bent into a parabola otherwise. Its minimum is 0, at (cx, cy).
typedef struct {
  double cx, cy, stretch, bend;
} Surface;

// The function to minimise. Lower is better.
static double value(const Surface *s, double x, double y) {
  const double dx = x - s->cx;
  const double r = y - s->cy - s->bend * dx * dx;
  return dx * dx + s->stretch * r * r;
}

// What the picture shows: log(1 + f).
static double field(void *context, double x, double y) { return av_log(1.0 + value(context, x, y)); }

static double digits(double v) { return av_log(v < 1e-30 ? 1e-30 : v) / LN10; }

// Draw the circle of radius sigma round the parent: most children land within it.
static void show_reach(AvPlane *plane, const double *ring, double x, double y, double sigma) {
  double circle[2 * RING];
  for (int k = 0; k < RING; k++) {
    circle[2 * k] = x + sigma * ring[2 * k];
    circle[2 * k + 1] = y + sigma * ring[2 * k + 1];
  }
  av_plane_path(plane, "step size", circle, RING, true, "frontier");
}

// Run the strategy for a number of generations; the final parent is marked.
static void evolve(AvPlane *plane, AvPlot *chart, AvTracer *t, const Surface *s, double start_x, double start_y,
                   double sigma, double grow, int generations, AvPrng *prng) {
  const double shrink = av_exp(-av_log(grow) / 4.0);  // grow^(-1/4): four failures undo one success
  double ring[2 * RING];
  for (int k = 0; k < RING; k++) {
    ring[2 * k] = av_cos(2.0 * AV_PI * k / RING);
    ring[2 * k + 1] = av_sin(2.0 * AV_PI * k / RING);
  }
  double x = start_x;
  double y = start_y;
  double here = value(s, x, y);
  const int parent = av_plane_add_labelled(plane, x, y, "parent", "dot");
  av_plane_path(plane, "trail", ((double[]){x, y}), 1, false, "path");
  show_reach(plane, ring, x, y, sigma);
  av_plot_add(chart, "value", 0, digits(here));
  av_plot_add(chart, "step size", 0, digits(sigma));
  int successes = 0;

  for (int generation = 1; generation <= generations; generation++) {
    const double nx = av_prng_next_gaussian(prng);
    const double cx = x + sigma * nx;
    const double ny = av_prng_next_gaussian(prng);
    const double cy = y + sigma * ny;
    const int child = av_plane_add_labelled(plane, cx, cy, "child", "dot");
    av_plane_probe(plane, child);
    const double there = value(s, cx, cy);
    if (there <= here) {  // the child is at least as good: it replaces the parent, and the steps grow
      x = cx;
      y = cy;
      here = there;
      av_plane_move(plane, parent, x, y);
      av_plane_extend(plane, "trail", x, y);
      successes++;
      av_set(t, "successes", av_int(successes));
      sigma = sigma * grow;
    } else {  // the parent survives, and the steps shrink
      av_plane_mark(plane, child, "rejected");
      sigma = sigma * shrink;
    }
    av_plane_remove(plane, child);
    av_set(t, "sigma", av_real(sigma));
    show_reach(plane, ring, x, y, sigma);
    av_plot_add(chart, "value", generation, digits(here));
    av_plot_add(chart, "step size", generation, digits(sigma));
  }

  av_plane_mark(plane, parent, "done");
  av_set(t, "success rate", av_real(generations > 0 ? (double)successes / generations : 0.0));
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *given = av_get(input, "surface");
  const Surface s = {av_at_real(given, 0), av_at_real(given, 1), av_at_real(given, 2), av_at_real(given, 3)};
  AvPlane *plane = av_plane(t, "landscape", av_get(input, "plane"));
  av_plane_field(plane, 41, 41, field, (void *)&s, false);
  av_legend(t, "path", "Parent's trail");
  av_legend(t, "frontier", "Circle of radius sigma");
  av_legend(t, "rejected", "Worse child");
  av_legend(t, "done", "Final parent");
  av_note(t, "The colours show log(1 + f), lower is better");
  const char *series[] = {"value", "step size"};
  AvPlot *chart = av_plot(t, "progress", series, 2, "generation", "log₁₀");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  evolve(plane, chart, t, &s, av_at_real(av_get(input, "start"), 0), av_at_real(av_get(input, "start"), 1),
         av_get_real(input, "sigma"), av_get_real(input, "grow"), (int)av_get_int(input, "generations"), &prng);
}

ALGOVIZ_TOPIC("optimization/evolution-strategy", run);

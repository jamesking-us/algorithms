// Particle swarm: particles fly over a landscape, each drawn to its own best find and to the swarm's.
#include <math.h>

#include "algoviz/topic.h"

typedef struct {
  double cx, cy, tall, wide;
} Hill;

typedef struct {
  const Hill *hills;
  int count;
} Landscape;

// The landscape: a sum of smooth hills. This is what the swarm tries to raise.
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

// The hills given in the input.
static Landscape read_hills(const AvJson *given) {
  Hill *hills = AV_NEW(Hill, av_len(given));
  for (int k = 0; k < av_len(given); k++) {
    const AvJson *hill = av_at(given, k);
    hills[k] = (Hill){av_at_real(hill, 0), av_at_real(hill, 1), av_at_real(hill, 2), av_at_real(hill, 3)};
  }
  return (Landscape){hills, av_len(given)};
}

// Fly the swarm; the best position any particle visited is marked at the end.
static void particle_swarm(AvPlane *plane, AvPlot *chart, AvTracer *t, const Landscape *land, int size, int iterations,
                           double inertia, double cognitive, double social, AvPrng *prng) {
  int *particles = AV_NEW(int, size);
  double *vx = AV_NEW(double, size);
  double *vy = AV_NEW(double, size);
  // Each particle remembers the best place it has been. The leader is the particle whose
  // memory is the highest of all, so its memory is the swarm's best.
  double *best_x = AV_NEW(double, size);
  double *best_y = AV_NEW(double, size);
  double *best_height = AV_NEW(double, size);
  int leader = 0;
  double total = 0.0;
  for (int i = 0; i < size; i++) {
    const double x = av_plane_x_min(plane) + av_prng_next_double(prng) * (av_plane_x_max(plane) - av_plane_x_min(plane));
    const double y = av_plane_y_min(plane) + av_prng_next_double(prng) * (av_plane_y_max(plane) - av_plane_y_min(plane));
    const int particle = av_plane_add(plane, x, y);
    av_plane_probe(plane, particle);
    particles[i] = particle;
    best_x[i] = x;
    best_y[i] = y;
    best_height[i] = height(land, x, y);
    total += best_height[i];
    if (best_height[i] > best_height[leader]) leader = i;
  }
  av_plane_mark(plane, particles[leader], "active");
  const int best = av_plane_add_labelled(plane, best_x[leader], best_y[leader], "best", "diamond");
  av_plot_add(chart, "best", 0, best_height[leader]);
  av_plot_add(chart, "mean", 0, total / size);

  for (int iteration = 1; iteration <= iterations; iteration++) {
    av_set(t, "iteration", av_int(iteration));
    total = 0.0;
    for (int i = 0; i < size; i++) {
      double x = av_plane_x(plane, particles[i]);
      double y = av_plane_y(plane, particles[i]);
      // New velocity: some of the old one, plus a random pull towards the particle's
      // own best place, plus a random pull towards the swarm's best place.
      double own = av_prng_next_double(prng);
      double swarm = av_prng_next_double(prng);
      vx[i] = inertia * vx[i] + cognitive * own * (best_x[i] - x) + social * swarm * (best_x[leader] - x);
      own = av_prng_next_double(prng);
      swarm = av_prng_next_double(prng);
      vy[i] = inertia * vy[i] + cognitive * own * (best_y[i] - y) + social * swarm * (best_y[leader] - y);
      // Move, staying on the map.
      x = fmin(fmax(x + vx[i], av_plane_x_min(plane)), av_plane_x_max(plane));
      y = fmin(fmax(y + vy[i], av_plane_y_min(plane)), av_plane_y_max(plane));
      av_plane_move(plane, particles[i], x, y);
      av_plane_probe(plane, particles[i]);
      const double here = height(land, x, y);
      total += here;

      if (here > best_height[i]) {
        best_x[i] = x;
        best_y[i] = y;
        best_height[i] = here;
        if (here > best_height[leader]) {
          // Another particle has beaten the swarm's best: it becomes the leader.
          av_plane_mark(plane, particles[leader], "idle");
          leader = i;
          av_plane_mark(plane, particles[leader], "active");
        }
        if (i == leader) av_plane_move(plane, best, x, y);
      }
    }
    av_plot_add(chart, "best", iteration, best_height[leader]);
    av_plot_add(chart, "mean", iteration, total / size);
  }

  av_plane_mark(plane, best, "path");
}

static void run(const AvJson *input, AvTracer *t) {
  Landscape land = read_hills(av_get(input, "hills"));
  AvPlane *plane = av_plane(t, "landscape", av_get(input, "plane"));
  av_plane_field(plane, 33, 33, field, &land, true);
  const char *series[] = {"best", "mean"};
  AvPlot *chart = av_plot(t, "height", series, 2, "iteration", "height");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  particle_swarm(plane, chart, t, &land, (int)av_get_int(input, "particles"), (int)av_get_int(input, "iterations"),
                 av_get_real(input, "inertia"), av_get_real(input, "cognitive"), av_get_real(input, "social"), &prng);
}

ALGOVIZ_TOPIC("optimization/particle-swarm", run);

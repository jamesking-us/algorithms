// A genetic algorithm: breed a population of candidate answers towards the top of a landscape.
#include <math.h>
#include <string.h>

#include "algoviz/topic.h"

typedef struct {
  double cx, cy, tall, wide;
} Hill;

typedef struct {
  const Hill *hills;
  int count;
} Landscape;

// The landscape: a sum of smooth hills. This is the fitness the algorithm tries to raise.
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

// The index of the largest fitness; the earliest one if several are equal.
static int fittest(const double *fitness, int n) {
  int best = 0;
  for (int i = 1; i < n; i++) {
    if (fitness[i] > fitness[best]) best = i;
  }
  return best;
}

// Selection: pick two individuals at random and return the fitter one.
static int tournament(AvPlane *plane, AvPrng *prng, const int *population, const double *fitness, int n) {
  const int a = av_prng_next_int(prng, n);
  const int b = av_prng_next_int(prng, n);
  av_plane_pair(plane, population[a], population[b]);
  const int winner = fitness[a] >= fitness[b] ? a : b;
  av_plane_mark(plane, population[winner], "active");
  return winner;
}

// Mutation: now and then, nudge a gene by a random amount. The result stays within bounds.
static double mutate(AvPrng *prng, double gene, double rate, double spread, double low, double high) {
  if (av_prng_next_double(prng) < rate) gene += av_prng_next_gaussian(prng) * spread;
  return fmin(fmax(gene, low), high);
}

// Add this generation's best and mean fitness to the chart.
static void record(AvPlot *chart, AvTracer *t, int generation, const double *fitness, int n) {
  double total = 0.0;
  for (int k = 0; k < n; k++) total += fitness[k];
  const double best = fitness[fittest(fitness, n)];
  av_plot_add(chart, "best", generation, best);
  av_plot_add(chart, "mean", generation, total / (double)n);
  av_set(t, "best fitness", av_real(best));
}

// Find the best position. An individual's two genes are its x and y.
static void genetic_algorithm(AvPlane *plane, AvPlot *chart, AvTracer *t, const Landscape *land, int size,
                              int generations, double rate, double spread, AvPrng *prng) {
  int *population = AV_NEW(int, size);
  double *fitness = AV_NEW(double, size);
  for (int k = 0; k < size; k++) {
    const double x = av_plane_x_min(plane) + av_prng_next_double(prng) * (av_plane_x_max(plane) - av_plane_x_min(plane));
    const double y = av_plane_y_min(plane) + av_prng_next_double(prng) * (av_plane_y_max(plane) - av_plane_y_min(plane));
    const int individual = av_plane_add(plane, x, y);
    av_plane_probe(plane, individual);
    population[k] = individual;
    fitness[k] = height(land, x, y);
  }
  record(chart, t, 0, fitness, size);

  int *children = AV_NEW(int, size);
  double *child_fitness = AV_NEW(double, size);
  for (int generation = 1; generation <= generations; generation++) {
    av_set(t, "generation", av_int(generation));
    // Elitism: the best individual passes to the next generation unchanged.
    const int elite = fittest(fitness, size);
    int child = av_plane_add(plane, av_plane_x(plane, population[elite]), av_plane_y(plane, population[elite]));
    av_plane_mark(plane, child, "frontier");
    int count = 0;
    children[count] = child;
    child_fitness[count++] = fitness[elite];

    while (count < size) {
      const int first = tournament(plane, prng, population, fitness, size);
      const int second = tournament(plane, prng, population, fitness, size);
      // Crossover: each gene comes from one parent or the other.
      const int x_parent = av_prng_next_int(prng, 2) == 0 ? first : second;
      const int y_parent = av_prng_next_int(prng, 2) == 0 ? first : second;
      const double x = av_plane_x(plane, population[x_parent]);
      const double y = av_plane_y(plane, population[y_parent]);
      child = av_plane_add(plane, x, y);
      av_plane_mark(plane, child, "frontier");
      const double mutated_x = mutate(prng, x, rate, spread, av_plane_x_min(plane), av_plane_x_max(plane));
      const double mutated_y = mutate(prng, y, rate, spread, av_plane_y_min(plane), av_plane_y_max(plane));
      if (mutated_x != x || mutated_y != y) av_plane_move(plane, child, mutated_x, mutated_y);
      av_plane_probe(plane, child);
      children[count] = child;
      child_fitness[count++] = height(land, mutated_x, mutated_y);
      av_plane_mark(plane, population[first], "idle");
      av_plane_mark(plane, population[second], "idle");
    }

    // The children replace their parents.
    av_plane_remove_all(plane, population, size);
    av_plane_mark_all(plane, children, size, "idle");
    memcpy(population, children, sizeof(int) * (size_t)size);
    memcpy(fitness, child_fitness, sizeof(double) * (size_t)size);
    record(chart, t, generation, fitness, size);
  }

  const int best = fittest(fitness, size);
  av_plane_mark(plane, population[best], "path");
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
  const char *series[] = {"best", "mean"};
  AvPlot *chart = av_plot(t, "fitness", series, 2, "generation", "fitness");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  genetic_algorithm(plane, chart, t, &land, (int)av_get_int(input, "population"), (int)av_get_int(input, "generations"),
                    av_get_real(input, "mutation_rate"), av_get_real(input, "mutation_spread"), &prng);
}

ALGOVIZ_TOPIC("optimization/genetic-algorithm", run);

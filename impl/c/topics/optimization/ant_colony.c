// Ant colony optimisation: ants build tours by chance, favouring short roads and roads on good tours.
#include <math.h>
#include <string.h>

#include "algoviz/topic.h"

// An n by n table of numbers, row by row.
typedef struct {
  int n;
  double *v;
} Matrix;

static double *cell(const Matrix *m, int i, int j) { return &m->v[i * m->n + j]; }

// The straight-line distance between every pair of cities.
static Matrix road_lengths(const double *xs, const double *ys, int n) {
  Matrix length = {n, AV_NEW(double, n * n)};
  for (int i = 0; i < n; i++) {
    for (int j = 0; j < n; j++) {
      const double dx = xs[i] - xs[j];
      const double dy = ys[i] - ys[j];
      *cell(&length, i, j) = sqrt(dx * dx + dy * dy);
    }
  }
  return length;
}

// The base multiplied by itself `exponent` times. The exponents here are small whole numbers.
static double power(double base, int exponent) {
  double result = 1.0;
  for (int k = 0; k < exponent; k++) result *= base;
  return result;
}

// The length of a round trip through the cities in the order given.
static double tour_length(const Matrix *length, const int *tour, int n) {
  double total = 0.0;
  for (int k = 0; k < n; k++) total += *cell(length, tour[k], tour[(k + 1) % n]);
  return total;
}

// The positions of a tour's cities, in the order it visits them.
static double *route(const double *xs, const double *ys, const int *tour, int n) {
  double *positions = AV_NEW(double, 2 * n);
  for (int k = 0; k < n; k++) {
    positions[2 * k] = xs[tour[k]];
    positions[2 * k + 1] = ys[tour[k]];
  }
  return positions;
}

// One ant's tour: from a random city, keep choosing the next city by chance, weighted by appeal.
static int *build_tour(AvPlane *plane, const int *cities, int n, const Matrix *length, const Matrix *pheromone,
                       int alpha, int beta, AvPrng *prng) {
  int current = av_prng_next_int(prng, n);
  bool *visited = AV_NEW(bool, n);
  visited[current] = true;
  int *tour = AV_NEW(int, n);
  int size = 0;
  tour[size++] = current;
  av_plane_mark(plane, cities[current], "active");
  av_plane_path(plane, "ant tour", ((double[]){av_plane_x(plane, cities[current]), av_plane_y(plane, cities[current])}),
                1, false, "frontier");

  double *appeal = AV_NEW(double, n);
  while (size < n) {
    // The appeal of a road is the strength of its trail to the power alpha
    // times its nearness (one over its length) to the power beta.
    for (int city = 0; city < n; city++) appeal[city] = 0.0;
    double total = 0.0;
    for (int city = 0; city < n; city++) {
      if (!visited[city]) {
        const double trail = power(*cell(pheromone, current, city), alpha);
        const double nearness = power(1.0 / *cell(length, current, city), beta);
        appeal[city] = trail * nearness;
        total += appeal[city];
      }
    }

    // Spin a wheel on which every city still to visit has a slice as wide as its appeal.
    double spin = av_prng_next_double(prng) * total;
    int chosen = -1;
    for (int city = 0; city < n; city++) {
      if (!visited[city]) {
        chosen = city;
        spin -= appeal[city];
        if (spin < 0.0) break;
      }
    }

    visited[chosen] = true;
    tour[size++] = chosen;
    current = chosen;
    av_plane_mark(plane, cities[current], "active");
    av_plane_extend(plane, "ant tour", av_plane_x(plane, cities[current]), av_plane_y(plane, cities[current]));
  }

  av_plane_mark_all(plane, cities, n, "idle");
  return tour;
}

// What the picture's field needs: the cities' positions and the trails.
typedef struct {
  const double *xs;
  const double *ys;
  int n;
  const Matrix *pheromone;
} Trails;

// For the picture only: the strongest trail that passes near a position, fading away from its road.
static double trail_near(void *context, double x, double y) {
  const Trails *trails = context;
  const double *xs = trails->xs;
  const double *ys = trails->ys;
  const double reach = 0.045;  // how far from a road its trail is still drawn
  double strongest = 0.0;
  const int n = trails->n;
  for (int i = 0; i < n; i++) {
    for (int j = i + 1; j < n; j++) {
      // How far along the road from i to j is the place on it nearest to (x, y)?
      const double road_x = xs[j] - xs[i];
      const double road_y = ys[j] - ys[i];
      double along = ((x - xs[i]) * road_x + (y - ys[i]) * road_y) / (road_x * road_x + road_y * road_y);
      if (along < 0.0) along = 0.0;
      if (along > 1.0) along = 1.0;
      const double dx = x - (xs[i] + along * road_x);
      const double dy = y - (ys[i] + along * road_y);
      const double shown = *cell(trails->pheromone, i, j) * (1.0 - (dx * dx + dy * dy) / (reach * reach));
      if (shown > strongest) strongest = shown;
    }
  }
  return floor(strongest * 100.0) / 100.0;  // hundredths are plenty for a picture
}

// Find the shortest tour any ant found, and its length. The cities must all be in different places.
static void ant_colony(AvPlane *plane, AvPlot *chart, AvTracer *t, const int *cities, int n, int ants, int iterations,
                       int alpha, int beta, double evaporation, double deposit, AvPrng *prng) {
  double *xs = AV_NEW(double, n);
  double *ys = AV_NEW(double, n);
  for (int k = 0; k < n; k++) {
    xs[k] = av_plane_x(plane, cities[k]);
    ys[k] = av_plane_y(plane, cities[k]);
  }
  const Matrix length = road_lengths(xs, ys, n);
  Matrix pheromone = {n, AV_NEW(double, n * n)};
  for (int k = 0; k < n * n; k++) pheromone.v[k] = 1.0;  // every road starts with the same trail
  Trails trails = {xs, ys, n, &pheromone};
  av_plane_field(plane, 49, 49, trail_near, &trails, false);
  int *best_tour = NULL;
  double best_length = 0.0;

  int **tours = AV_NEW(int *, ants);
  double *lengths = AV_NEW(double, ants);
  for (int iteration = 1; iteration <= iterations; iteration++) {
    av_set(t, "iteration", av_int(iteration));
    double total = 0.0;
    for (int ant = 0; ant < ants; ant++) {
      if (iteration > 1) av_pause(t);  // after the first iteration only the finished tour is shown
      int *tour = build_tour(plane, cities, n, &length, &pheromone, alpha, beta, prng);
      av_resume(t);
      const double travelled = tour_length(&length, tour, n);
      av_plane_path(plane, "ant tour", route(xs, ys, tour, n), n, true, "frontier");
      av_set(t, "tour length", av_real(travelled));
      if (best_tour == NULL || travelled < best_length) {
        best_tour = tour;
        best_length = travelled;
        av_plane_path(plane, "best tour", route(xs, ys, tour, n), n, true, "path");
        av_set(t, "best length", av_real(best_length));
      }
      tours[ant] = tour;
      lengths[ant] = travelled;
      total += travelled;
    }

    // Every trail fades a little, then each ant strengthens the roads of its own tour:
    // the shorter the tour, the more it lays down.
    const double kept = 1.0 - evaporation;
    for (int i = 0; i < n; i++) {
      for (int j = 0; j < n; j++) *cell(&pheromone, i, j) *= kept;
    }
    for (int ant = 0; ant < ants; ant++) {
      for (int k = 0; k < n; k++) {
        const int a = tours[ant][k];
        const int b = tours[ant][(k + 1) % n];
        *cell(&pheromone, a, b) += deposit / lengths[ant];
        *cell(&pheromone, b, a) = *cell(&pheromone, a, b);
      }
    }
    av_plane_field(plane, 49, 49, trail_near, &trails, false);
    av_plot_add(chart, "best", iteration, best_length);
    av_plot_add(chart, "mean", iteration, total / (double)ants);
    if (iteration == 1 && iterations > 1) {
      av_note(t, "That iteration showed every choice. From here on each ant's finished tour is drawn in one step");
    }
  }

  av_plane_path(plane, "ant tour", NULL, 0, false, NULL);
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "map", av_get(input, "plane"));
  const AvJson *given = av_get(input, "cities");
  const int n = av_len(given);
  int *cities = AV_NEW(int, n);
  for (int k = 0; k < n; k++) {
    const AvJson *city = av_at(given, k);
    cities[k] = av_plane_add_labelled(plane, av_get_real(city, "x"), av_get_real(city, "y"), av_get_str(city, "label"),
                                      "dot");
  }
  const char *series[] = {"best", "mean"};
  AvPlot *chart = av_plot(t, "length", series, 2, "iteration", "tour length");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  ant_colony(plane, chart, t, cities, n, (int)av_get_int(input, "ants"), (int)av_get_int(input, "iterations"),
             (int)av_get_int(input, "alpha"), (int)av_get_int(input, "beta"), av_get_real(input, "evaporation"),
             av_get_real(input, "deposit"), &prng);
}

ALGOVIZ_TOPIC("optimization/ant-colony", run);

// 2-opt: improve a travelling-salesman tour by exchanging two of its edges, until no exchange helps.
#include "algoviz/topic.h"

// An exchange must save more than rounding error. Without this margin two tours of equal length
// could be exchanged for one another for ever.
#define MARGIN 1e-9

// An n by n table of distances, row by row.
typedef struct {
  int n;
  double *v;
} Table;

static double dist(const Table *table, int a, int b) { return table->v[a * table->n + b]; }

// City names: A, B, ..., Z, then A1, B1, ...
static const char *city_name(int i) {
  const char letter = (char)('A' + i % 26);
  return i < 26 ? av_format("%c", letter) : av_format("%c%d", letter, i / 26);
}

// The square root by Newton's iteration.
//
// A tour's length is a sum of distances, so unlike most of geometry this needs real square roots.
// Newton's iteration is written out, with a fixed number of steps, so that all four languages of
// this site compute exactly the same lengths. In your own code, call sqrt.
static double square_root(double value) {
  if (value <= 0.0) return 0.0;
  double root = (value + 1.0) / 2.0;  // never below the true root
  for (int step = 0; step < 40; step++) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

// The straight-line distance between every two of the cities 0..cities-1, worked out once.
static Table distances(const AvPlane *plane, int cities) {
  Table table = {cities, AV_NEW(double, cities * cities)};
  for (int a = 0; a < cities; a++) {
    for (int b = 0; b < cities; b++) {
      const double dx = av_plane_x(plane, b) - av_plane_x(plane, a);
      const double dy = av_plane_y(plane, b) - av_plane_y(plane, a);
      table.v[a * cities + b] = square_root(dx * dx + dy * dy);
    }
  }
  return table;
}

// The length of the closed tour: every leg, and the leg from the last city back to the first.
static double tour_length(const int *tour, int n, const Table *distance) {
  double total = 0.0;
  for (int i = 0; i < n; i++) {
    total += dist(distance, tour[i], tour[(i + 1) % n]);
  }
  return total;
}

// Draw the leg from a to b as the named path.
static void edge(AvPlane *plane, const char *name, int a, int b, int line) {
  av_plane_path_(plane, name, ((double[]){av_plane_x(plane, a), av_plane_y(plane, a), av_plane_x(plane, b), av_plane_y(plane, b)}),
                 2, false, "active", false, line);
}

// Where the cities of the tour are, in the order they are visited.
static double *route(const AvPlane *plane, const int *tour, int n) {
  double *positions = AV_NEW(double, 2 * n);
  for (int k = 0; k < n; k++) {
    positions[2 * k] = av_plane_x(plane, tour[k]);
    positions[2 * k + 1] = av_plane_y(plane, tour[k]);
  }
  return positions;
}

// Add the tour's length after this many exchanges to the chart.
static void record(AvPlot *chart, AvTracer *t, int exchanges, double length) {
  av_plot_add(chart, "length", exchanges, length);
  av_set(t, "tour length", av_real(length));
}

// Shorten the tour in place until no exchange of two edges shortens it further.
static void two_opt(AvPlane *plane, AvPlot *chart, AvTracer *t, int *tour, int n, const Table *distance) {
  int exchanges = 0;
  record(chart, t, exchanges, tour_length(tour, n, distance));
  int sweep = 0;
  bool improved = true;
  while (improved) {
    improved = false;
    sweep++;
    av_set(t, "sweep", av_int(sweep));
    for (int i = 0; i < n - 2; i++) {
      edge(plane, "first edge", tour[i], tour[i + 1], __LINE__);
      for (int j = i + 2; j < n; j++) {
        if (i == 0 && j == n - 1) continue;  // these two edges meet at the first city: there is nothing to exchange
        const int a = tour[i];
        const int b = tour[i + 1];
        const int c = tour[j];
        const int d = tour[(j + 1) % n];
        edge(plane, "second edge", c, d, __LINE__);
        // Replace the edges a-b and c-d by a-c and b-d: is that shorter?
        const double saving = dist(distance, a, b) + dist(distance, c, d) - (dist(distance, a, c) + dist(distance, b, d));
        if (saving > MARGIN) {
          // The exchange reverses the part of the tour from b to c.
          for (int lo = i + 1, hi = j; lo < hi; lo++, hi--) {
            const int swap = tour[lo];
            tour[lo] = tour[hi];
            tour[hi] = swap;
          }
          improved = true;
          exchanges++;
          av_plane_path(plane, "tour", route(plane, tour, n), n, true, NULL);
          edge(plane, "first edge", a, c, __LINE__);
          edge(plane, "second edge", b, d, __LINE__);
          record(chart, t, exchanges, tour_length(tour, n, distance));
        }
      }
    }
  }
  av_note(t, "A whole sweep found no exchange that shortens the tour: it is 2-optimal");
  av_plane_path(plane, "first edge", NULL, 0, false, NULL);
  av_plane_path(plane, "second edge", NULL, 0, false, NULL);
  av_plane_path(plane, "tour", route(plane, tour, n), n, true, "done");
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "plane", av_get(input, "plane"));
  const AvJson *given = av_get(input, "cities");
  const int n = av_len(given);
  int *tour = AV_NEW(int, n);  // in the order given
  for (int k = 0; k < n; k++) {
    const AvJson *city = av_at(given, k);
    tour[k] = av_plane_add_labelled(plane, av_at_real(city, 0), av_at_real(city, 1), city_name(k), "dot");
  }
  av_plane_path(plane, "tour", route(plane, tour, n), n, true, NULL);
  const char *series[] = {"length"};
  AvPlot *chart = av_plot(t, "tour length", series, 1, "exchanges", "length");
  const Table distance = distances(plane, n);
  two_opt(plane, chart, t, tour, n, &distance);
}

ALGOVIZ_TOPIC("optimization/two-opt", run);

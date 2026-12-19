// k-medoids (PAM): pick k of the points as centres, then keep making the one swap of a centre for a point that lowers the total distance most.
#include <math.h>

#include "algoviz/topic.h"

// Manhattan distance: k-medoids works with any measure of dissimilarity, and this one needs no square root.
static double distance(const AvPlane *plane, int a, int b) {
  return fabs(av_plane_x(plane, a) - av_plane_x(plane, b)) + fabs(av_plane_y(plane, a) - av_plane_y(plane, b));
}

// The index of the medoid closest to the point; the earliest one if several are equally close.
static int nearest(const AvPlane *plane, int point, const int *medoids, int k) {
  int best = 0;
  for (int c = 1; c < k; c++) {
    if (distance(plane, point, medoids[c]) < distance(plane, point, medoids[best])) best = c;
  }
  return best;
}

// What PAM reduces: the sum of the distances from every point to its nearest medoid.
static double total_cost(const AvPlane *plane, const int *points, int n, const int *medoids, int k) {
  double total = 0.0;
  for (int i = 0; i < n; i++) total += distance(plane, points[i], medoids[nearest(plane, points[i], medoids, k)]);
  return total;
}

// Make the best improving swap until none improves. Leaves the medoids in `medoids`.
static void k_medoids(AvPlane *plane, AvPlot *chart, AvTracer *t, const int *points, int n, int *medoids, int k,
                      const int *markers, int max_swaps) {
  int *groups = AV_NEW(int, n);
  for (int i = 0; i < n; i++) groups[i] = -1;
  int *trial = AV_NEW(int, k);
  for (int swap = 0; swap <= max_swaps; swap++) {
    // Everyone joins the nearest medoid; show the total distance this costs.
    for (int i = 0; i < n; i++) {
      const int group = nearest(plane, points[i], medoids, k);
      if (group != groups[i]) {
        groups[i] = group;
        av_plane_group(plane, points[i], group);
      }
    }
    const double cost = total_cost(plane, points, n, medoids, k);
    av_set(t, "cost", av_real(cost));
    av_plot_add(chart, "cost", swap, cost);
    if (swap == max_swaps) break;

    // Try every swap of a medoid for a point that is not one, and remember the cheapest.
    double best_cost = cost;
    int best_c = -1;
    int best_point = -1;
    for (int c = 0; c < k; c++) {
      for (int i = 0; i < n; i++) {
        const int p = points[i];
        bool is_medoid = false;
        for (int m = 0; m < k; m++) {
          if (medoids[m] == p) is_medoid = true;
        }
        if (is_medoid) continue;
        av_plane_pair(plane, medoids[c], p);
        memcpy(trial, medoids, sizeof(int) * (size_t)k);
        trial[c] = p;
        const double trial_cost = total_cost(plane, points, n, trial, k);
        av_set(t, "candidate cost", av_real(trial_cost));
        if (trial_cost < best_cost) {
          best_cost = trial_cost;
          best_c = c;
          best_point = p;
        }
      }
    }
    av_set(t, "candidate cost", av_null());
    if (best_c < 0) {
      av_note(t, "No swap lowers the total distance: finished");
      break;
    }
    medoids[best_c] = best_point;
    av_plane_move(plane, markers[best_c], av_plane_x(plane, best_point), av_plane_y(plane, best_point));
  }
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "data", av_get(input, "plane"));
  const AvJson *items = av_get(input, "points");
  const int n = av_len(items);
  int *points = AV_NEW(int, n);
  for (int i = 0; i < n; i++) points[i] = av_plane_add(plane, av_at_real(av_at(items, i), 0), av_at_real(av_at(items, i), 1));
  static const char *const series[] = {"cost"};
  AvPlot *chart = av_plot(t, "cost", series, 1, "swap", "total distance");

  // Start from k different points chosen at random.
  int *order = AV_NEW(int, n);
  for (int i = 0; i < n; i++) order[i] = i;
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  av_prng_shuffle(&prng, order, n);
  const int k = (int)av_get_int(input, "k");
  int *medoids = AV_NEW(int, k);
  int *markers = AV_NEW(int, k);
  for (int c = 0; c < k; c++) {
    const int medoid = points[order[c]];
    medoids[c] = medoid;
    const int marker = av_plane_add_labelled(plane, av_plane_x(plane, medoid), av_plane_y(plane, medoid),
                                             av_format("medoid %d", c + 1), "diamond");
    av_plane_group(plane, marker, c);
    markers[c] = marker;
  }
  k_medoids(plane, chart, t, points, n, medoids, k, markers, (int)av_get_int(input, "max_swaps"));
}

ALGOVIZ_TOPIC("machine-learning/k-medoids", run);

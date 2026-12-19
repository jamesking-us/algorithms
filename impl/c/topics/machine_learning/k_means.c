// k-means: split points into k groups by moving each group's centroid to the mean of its points.
#include "algoviz/topic.h"

// The squared straight-line distance between two points of the plane.
static double squared_distance(const AvPlane *plane, int a, int b) {
  const double dx = av_plane_x(plane, a) - av_plane_x(plane, b);
  const double dy = av_plane_y(plane, a) - av_plane_y(plane, b);
  return dx * dx + dy * dy;
}

// Initialisation: start each centroid on a different data point, chosen at random.
static int *choose_centroids(AvPlane *plane, const AvInts *points, int k, AvPrng *prng) {
  int *order = AV_NEW(int, points->len);
  for (int i = 0; i < points->len; i++) order[i] = i;
  av_prng_shuffle(prng, order, points->len);
  int *centroids = AV_NEW(int, k);
  for (int c = 0; c < k; c++) {
    const int start = points->items[order[c]];
    const int centroid = av_plane_add_labelled(plane, av_plane_x(plane, start), av_plane_y(plane, start),
                                               av_format("centre %d", c + 1), "diamond");
    av_plane_group(plane, centroid, c);
    centroids[c] = centroid;
  }
  return centroids;
}

// The index of the centroid closest to the point; the earliest one if several are equally close.
static int nearest(AvPlane *plane, int point, const int *centroids, int k) {
  int best = 0;
  double best_distance = 0.0;
  for (int c = 0; c < k; c++) {
    av_plane_pair(plane, point, centroids[c]);
    const double distance = squared_distance(plane, point, centroids[c]);
    if (c == 0 || distance < best_distance) {
      best = c;
      best_distance = distance;
    }
  }
  return best;
}

// What k-means reduces: the sum of squared distances from every point to its own centroid.
static double total_error(const AvPlane *plane, const AvInts *points, const int *centroids, const int *assignment) {
  double total = 0.0;
  for (int i = 0; i < points->len; i++) {
    total += squared_distance(plane, points->items[i], centroids[assignment[i]]);
  }
  return total;
}

// Move the centroids until no point changes group. Return the group of each point.
static int *k_means(AvPlane *plane, AvPlot *chart, AvTracer *t, const AvInts *points, const int *centroids, int k,
                    int max_rounds) {
  int *assignment = AV_NEW(int, points->len);
  for (int i = 0; i < points->len; i++) assignment[i] = -1;
  for (int round = 1; round <= max_rounds; round++) {
    av_set(t, "round", av_int(round));
    // Assignment step: every point joins the group of its nearest centroid.
    int changed = 0;
    for (int i = 0; i < points->len; i++) {
      const int group = nearest(plane, points->items[i], centroids, k);
      if (group != assignment[i]) {
        assignment[i] = group;
        av_plane_group(plane, points->items[i], group);
        changed++;
      }
    }
    av_set(t, "changed", av_int(changed));
    av_plot_add(chart, "error", round, total_error(plane, points, centroids, assignment));
    if (changed == 0) {
      av_note(t, "No point changed group, so no centroid will move: finished");
      break;
    }

    // Update step: every centroid moves to the mean of its group.
    for (int c = 0; c < k; c++) {
      double sum_x = 0.0;
      double sum_y = 0.0;
      int count = 0;
      for (int i = 0; i < points->len; i++) {
        if (assignment[i] == c) {
          sum_x += av_plane_x(plane, points->items[i]);
          sum_y += av_plane_y(plane, points->items[i]);
          count++;
        }
      }
      if (count == 0) continue;  // a centroid that lost all its points stays where it is
      const double mean_x = sum_x / count;
      const double mean_y = sum_y / count;
      if (mean_x != av_plane_x(plane, centroids[c]) || mean_y != av_plane_y(plane, centroids[c])) {
        av_plane_move(plane, centroids[c], mean_x, mean_y);
      }
    }
  }
  return assignment;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "data", av_get(input, "plane"));
  AvInts points = {0};
  const AvJson *data = av_get(input, "points");
  for (int i = 0; i < av_len(data); i++) {
    av_push(&points, av_plane_add(plane, av_at_real(av_at(data, i), 0), av_at_real(av_at(data, i), 1)));
  }
  const char *series[] = {"error"};
  AvPlot *chart = av_plot(t, "error", series, 1, "round", "squared distance");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const int k = (int)av_get_int(input, "k");
  const int *centroids = choose_centroids(plane, &points, k, &prng);
  k_means(plane, chart, t, &points, centroids, k, (int)av_get_int(input, "max_rounds"));
}

ALGOVIZ_TOPIC("machine-learning/k-means", run);

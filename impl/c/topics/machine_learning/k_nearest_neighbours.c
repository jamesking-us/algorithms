// k-nearest neighbours: classify a new point by a vote among the k labelled points closest to it.
#include <math.h>

#include "algoviz/topic.h"

// The squared straight-line distance between two points of the plane.
static double squared_distance(const AvPlane *plane, int a, int b) {
  const double dx = av_plane_x(plane, a) - av_plane_x(plane, b);
  const double dy = av_plane_y(plane, a) - av_plane_y(plane, b);
  return dx * dx + dy * dy;
}

// The indices of the k points nearest the query, nearest first. Of two equally near, the earlier comes first.
static AvInts k_nearest(AvPlane *plane, int query, const int *points, int count, int k) {
  AvInts nearest = {0};
  AvReals distances = {0};
  for (int i = 0; i < count; i++) {
    av_plane_pair(plane, query, points[i]);
    const double distance = squared_distance(plane, query, points[i]);
    // Find where this point belongs among the nearest found so far.
    int place = nearest.len;
    while (place > 0 && distance < distances.items[place - 1]) place--;
    if (place < k) {
      av_insert(&nearest, place, i);
      av_insert(&distances, place, distance);
      av_plane_mark(plane, points[i], "frontier");
      if (nearest.len > k) {
        av_plane_mark(plane, points[nearest.items[k]], "idle");
        nearest.len--;
        distances.len--;
      }
    }
  }
  return nearest;
}

enum { kSides = 48 };

// Positions around a circle, close enough together to draw it: kSides points as x0, y0, x1, y1, ...
static const double *circle(double cx, double cy, double radius) {
  double *around = AV_NEW(double, 2 * kSides);
  for (int s = 0; s < kSides; s++) {
    const double angle = 2.0 * AV_PI * s / kSides;
    around[2 * s] = cx + radius * av_cos(angle);
    around[2 * s + 1] = cy + radius * av_sin(angle);
  }
  return around;
}

// Return the class most common among the k nearest points. A tie goes to the tied class with the nearest point.
static int classify(AvPlane *plane, AvTracer *t, int query, const int *points, const int *labels, int count, int k) {
  const AvInts neighbours = k_nearest(plane, query, points, count, k);
  const int farthest = points[av_last(&neighbours)];
  const double reach = sqrt(squared_distance(plane, query, farthest));
  av_plane_path(plane, "reach", circle(av_plane_x(plane, query), av_plane_y(plane, query), reach), kSides, true, NULL);
  int *marked = AV_NEW(int, neighbours.len);
  for (int j = 0; j < neighbours.len; j++) marked[j] = points[neighbours.items[j]];
  av_plane_mark_all(plane, marked, neighbours.len, "idle");

  int largest = labels[0];
  for (int i = 1; i < count; i++) {
    if (labels[i] > largest) largest = labels[i];
  }
  int *votes = AV_NEW(int, largest + 1);
  for (int j = 0; j < neighbours.len; j++) {
    const int i = neighbours.items[j];
    av_plane_probe(plane, points[i]);
    votes[labels[i]]++;
    av_set(t, av_format("votes for group %d", labels[i] + 1), av_int(votes[labels[i]]));
  }

  int winner = labels[neighbours.items[0]];
  for (int j = 0; j < neighbours.len; j++) {  // nearest first, so on equal votes the nearer class is kept
    const int i = neighbours.items[j];
    if (votes[labels[i]] > votes[winner]) winner = labels[i];
  }
  av_plane_group(plane, query, winner);
  return winner;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "data", av_get(input, "plane"));
  const AvJson *items = av_get(input, "points");
  const int count = av_len(items);
  int *points = AV_NEW(int, count);
  int *labels = AV_NEW(int, count);
  for (int i = 0; i < count; i++) {
    const AvJson *item = av_at(items, i);
    const int label = (int)av_at_int(item, 2);
    const int point = av_plane_add(plane, av_at_real(item, 0), av_at_real(item, 1));
    av_plane_group(plane, point, label);
    points[i] = point;
    labels[i] = label;
  }
  const AvJson *at = av_get(input, "query");
  const int query = av_plane_add_labelled(plane, av_at_real(at, 0), av_at_real(at, 1), "query", "diamond");
  const int k = (int)av_get_int(input, "k");
  av_set(t, "k", av_int(k));
  classify(plane, t, query, points, labels, count, k);
}

ALGOVIZ_TOPIC("machine-learning/k-nearest-neighbours", run);

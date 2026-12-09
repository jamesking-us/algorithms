// k-means: split points into k groups by moving each group's centroid to the mean of its points.
#include <cstdint>
#include <numeric>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The squared straight-line distance between two points of the plane.
double squared_distance(const TracedPlane& plane, int a, int b) {
  const double dx = plane.x(a) - plane.x(b);
  const double dy = plane.y(a) - plane.y(b);
  return dx * dx + dy * dy;
}

// Initialisation: start each centroid on a different data point, chosen at random.
std::vector<int> choose_centroids(TracedPlane& plane, const std::vector<int>& points, int k, Prng& prng) {
  std::vector<int> order(points.size());
  std::iota(order.begin(), order.end(), 0);
  prng.shuffle(order);
  std::vector<int> centroids;
  for (int c = 0; c < k; c++) {
    const int start = points[order[c]];
    const int centroid = plane.add(plane.x(start), plane.y(start), "centre " + std::to_string(c + 1), "diamond");
    plane.group(centroid, c);
    centroids.push_back(centroid);
  }
  return centroids;
}

// The index of the centroid closest to the point; the earliest one if several are equally close.
int nearest(TracedPlane& plane, int point, const std::vector<int>& centroids) {
  int best = 0;
  double best_distance = 0.0;
  for (int c = 0; c < static_cast<int>(centroids.size()); c++) {
    plane.pair(point, centroids[c]);
    const double distance = squared_distance(plane, point, centroids[c]);
    if (c == 0 || distance < best_distance) {
      best = c;
      best_distance = distance;
    }
  }
  return best;
}

// What k-means reduces: the sum of squared distances from every point to its own centroid.
double total_error(const TracedPlane& plane, const std::vector<int>& points, const std::vector<int>& centroids,
                   const std::vector<int>& assignment) {
  double total = 0.0;
  for (std::size_t i = 0; i < points.size(); i++) {
    total += squared_distance(plane, points[i], centroids[assignment[i]]);
  }
  return total;
}

// Move the centroids until no point changes group. Return the group of each point.
std::vector<int> k_means(TracedPlane& plane, TracedPlot& chart, Tracer& t, const std::vector<int>& points,
                         const std::vector<int>& centroids, int max_rounds) {
  std::vector<int> assignment(points.size(), -1);
  for (int round = 1; round <= max_rounds; round++) {
    t.set("round", round);
    // Assignment step: every point joins the group of its nearest centroid.
    int changed = 0;
    for (std::size_t i = 0; i < points.size(); i++) {
      const int group = nearest(plane, points[i], centroids);
      if (group != assignment[i]) {
        assignment[i] = group;
        plane.group(points[i], group);
        changed++;
      }
    }
    t.set("changed", changed);
    chart.add("error", round, total_error(plane, points, centroids, assignment));
    if (changed == 0) {
      t.note("No point changed group, so no centroid will move: finished");
      break;
    }

    // Update step: every centroid moves to the mean of its group.
    for (int c = 0; c < static_cast<int>(centroids.size()); c++) {
      double sum_x = 0.0;
      double sum_y = 0.0;
      int count = 0;
      for (std::size_t i = 0; i < points.size(); i++) {
        if (assignment[i] == c) {
          sum_x += plane.x(points[i]);
          sum_y += plane.y(points[i]);
          count++;
        }
      }
      if (count == 0) continue;  // a centroid that lost all its points stays where it is
      const double mean_x = sum_x / count;
      const double mean_y = sum_y / count;
      if (mean_x != plane.x(centroids[c]) || mean_y != plane.y(centroids[c])) {
        plane.move(centroids[c], mean_x, mean_y);
      }
    }
  }
  return assignment;
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("data", input["plane"]);
  std::vector<int> points;
  for (const Json& point : input["points"].as_array()) {
    points.push_back(plane.add(point[0].as_double(), point[1].as_double()));
  }
  TracedPlot chart = t.plot("error", {"error"}, "round", "squared distance");
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const std::vector<int> centroids = choose_centroids(plane, points, static_cast<int>(input["k"].as_int()), prng);
  k_means(plane, chart, t, points, centroids, static_cast<int>(input["max_rounds"].as_int()));
}

ALGOVIZ_TOPIC("machine-learning/k-means", run)

}  // namespace

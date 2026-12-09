// k-medoids (PAM): pick k of the points as centres, then keep making the one swap of a centre for a point that lowers the total distance most.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Manhattan distance: k-medoids works with any measure of dissimilarity, and this one needs no square root.
double distance(const TracedPlane& plane, int a, int b) {
  return std::fabs(plane.x(a) - plane.x(b)) + std::fabs(plane.y(a) - plane.y(b));
}

// The index of the medoid closest to the point; the earliest one if several are equally close.
int nearest(const TracedPlane& plane, int point, const std::vector<int>& medoids) {
  int best = 0;
  for (int c = 1; c < static_cast<int>(medoids.size()); c++) {
    if (distance(plane, point, medoids[c]) < distance(plane, point, medoids[best])) best = c;
  }
  return best;
}

// What PAM reduces: the sum of the distances from every point to its nearest medoid.
double total_cost(const TracedPlane& plane, const std::vector<int>& points, const std::vector<int>& medoids) {
  double total = 0.0;
  for (int p : points) total += distance(plane, p, medoids[nearest(plane, p, medoids)]);
  return total;
}

// Make the best improving swap until none improves. Return the medoids.
std::vector<int> k_medoids(TracedPlane& plane, TracedPlot& chart, Tracer& t, const std::vector<int>& points,
                           std::vector<int> medoids, const std::vector<int>& markers, int max_swaps) {
  std::vector<int> groups(points.size(), -1);
  for (int swap = 0; swap <= max_swaps; swap++) {
    // Everyone joins the nearest medoid; show the total distance this costs.
    for (std::size_t i = 0; i < points.size(); i++) {
      const int group = nearest(plane, points[i], medoids);
      if (group != groups[i]) {
        groups[i] = group;
        plane.group(points[i], group);
      }
    }
    const double cost = total_cost(plane, points, medoids);
    t.set("cost", cost);
    chart.add("cost", swap, cost);
    if (swap == max_swaps) break;

    // Try every swap of a medoid for a point that is not one, and remember the cheapest.
    double best_cost = cost;
    int best_c = -1;
    int best_point = -1;
    for (int c = 0; c < static_cast<int>(medoids.size()); c++) {
      for (int p : points) {
        if (std::find(medoids.begin(), medoids.end(), p) != medoids.end()) continue;
        plane.pair(medoids[c], p);
        std::vector<int> trial = medoids;
        trial[c] = p;
        const double trial_cost = total_cost(plane, points, trial);
        t.set("candidate cost", trial_cost);
        if (trial_cost < best_cost) {
          best_cost = trial_cost;
          best_c = c;
          best_point = p;
        }
      }
    }
    t.set("candidate cost", Json());
    if (best_c < 0) {
      t.note("No swap lowers the total distance: finished");
      break;
    }
    medoids[best_c] = best_point;
    plane.move(markers[best_c], plane.x(best_point), plane.y(best_point));
  }
  return medoids;
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("data", input["plane"]);
  std::vector<int> points;
  for (const Json& at : input["points"].as_array()) points.push_back(plane.add(at[0].as_double(), at[1].as_double()));
  TracedPlot chart = t.plot("cost", {"cost"}, "swap", "total distance");

  // Start from k different points chosen at random.
  std::vector<int> order(points.size());
  std::iota(order.begin(), order.end(), 0);
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  prng.shuffle(order);
  std::vector<int> medoids;
  std::vector<int> markers;
  const int k = static_cast<int>(input["k"].as_int());
  for (int c = 0; c < k; c++) {
    const int medoid = points[order[c]];
    medoids.push_back(medoid);
    const int marker = plane.add(plane.x(medoid), plane.y(medoid), "medoid " + std::to_string(c + 1), "diamond");
    plane.group(marker, c);
    markers.push_back(marker);
  }
  k_medoids(plane, chart, t, points, medoids, markers, static_cast<int>(input["max_swaps"].as_int()));
}

ALGOVIZ_TOPIC("machine-learning/k-medoids", run)

}  // namespace

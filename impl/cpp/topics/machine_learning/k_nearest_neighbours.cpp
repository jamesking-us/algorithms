// k-nearest neighbours: classify a new point by a vote among the k labelled points closest to it.
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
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

// The indices of the k points nearest the query, nearest first. Of two equally near, the earlier comes first.
std::vector<int> k_nearest(TracedPlane& plane, int query, const std::vector<int>& points, int k) {
  std::vector<int> nearest;
  std::vector<double> distances;
  for (int i = 0; i < static_cast<int>(points.size()); i++) {
    plane.pair(query, points[i]);
    const double distance = squared_distance(plane, query, points[i]);
    // Find where this point belongs among the nearest found so far.
    int place = static_cast<int>(nearest.size());
    while (place > 0 && distance < distances[place - 1]) place--;
    if (place < k) {
      nearest.insert(nearest.begin() + place, i);
      distances.insert(distances.begin() + place, distance);
      plane.mark(points[i], "frontier");
      if (static_cast<int>(nearest.size()) > k) {
        plane.mark(points[nearest[k]], "idle");
        nearest.pop_back();
        distances.pop_back();
      }
    }
  }
  return nearest;
}

// Positions around a circle, close enough together to draw it.
std::vector<std::pair<double, double>> circle(double cx, double cy, double radius) {
  const int sides = 48;
  std::vector<std::pair<double, double>> around;
  for (int s = 0; s < sides; s++) {
    const double angle = 2.0 * fmath::PI * s / sides;
    around.emplace_back(cx + radius * fmath::cos(angle), cy + radius * fmath::sin(angle));
  }
  return around;
}

// Return the class most common among the k nearest points. A tie goes to the tied class with the nearest point.
int classify(TracedPlane& plane, Tracer& t, int query, const std::vector<int>& points, const std::vector<int>& labels, int k) {
  const std::vector<int> neighbours = k_nearest(plane, query, points, k);
  const int farthest = points[neighbours.back()];
  const double reach = std::sqrt(squared_distance(plane, query, farthest));
  plane.path("reach", circle(plane.x(query), plane.y(query), reach), true);
  std::vector<int> marked;
  for (int i : neighbours) marked.push_back(points[i]);
  plane.mark_all(marked, "idle");

  std::vector<int> votes(*std::max_element(labels.begin(), labels.end()) + 1, 0);
  for (int i : neighbours) {
    plane.probe(points[i]);
    votes[labels[i]]++;
    t.set("votes for group " + std::to_string(labels[i] + 1), votes[labels[i]]);
  }

  int winner = labels[neighbours.front()];
  for (int i : neighbours) {  // nearest first, so on equal votes the nearer class is kept
    if (votes[labels[i]] > votes[winner]) winner = labels[i];
  }
  plane.group(query, winner);
  return winner;
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("data", input["plane"]);
  std::vector<int> points;
  std::vector<int> labels;
  for (const Json& item : input["points"].as_array()) {
    const int label = static_cast<int>(item[2].as_int());
    const int point = plane.add(item[0].as_double(), item[1].as_double());
    plane.group(point, label);
    points.push_back(point);
    labels.push_back(label);
  }
  const int query = plane.add(input["query"][0].as_double(), input["query"][1].as_double(), "query", "diamond");
  const int k = static_cast<int>(input["k"].as_int());
  t.set("k", k);
  classify(plane, t, query, points, labels, k);
}

ALGOVIZ_TOPIC("machine-learning/k-nearest-neighbours", run)

}  // namespace

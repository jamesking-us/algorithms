// DBSCAN: grow each cluster outward from points with enough close neighbours; what no cluster reaches is noise.
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int UNVISITED = -2;
const int NOISE = -1;

// Every point within eps of point p, p itself included, in input order.
std::vector<int> neighbours(const TracedPlane& plane, const std::vector<int>& points, int p, double eps) {
  std::vector<int> near;
  for (int q = 0; q < static_cast<int>(points.size()); q++) {
    const double dx = plane.x(points[q]) - plane.x(points[p]);
    const double dy = plane.y(points[q]) - plane.y(points[p]);
    if (dx * dx + dy * dy <= eps * eps) near.push_back(q);
  }
  return near;
}

// Positions around a circle, close enough together to draw it.
std::vector<std::pair<double, double>> circle(double cx, double cy, double radius) {
  const int sides = 40;
  std::vector<std::pair<double, double>> around;
  for (int s = 0; s < sides; s++) {
    const double angle = 2.0 * fmath::PI * s / sides;
    around.emplace_back(cx + radius * fmath::cos(angle), cy + radius * fmath::sin(angle));
  }
  return around;
}

// One run of DBSCAN over the points of a plane.
class Dbscan {
 public:
  Dbscan(TracedPlane& plane, TracedQueue& queue, Tracer& t, std::vector<int> points, double eps, int min_points)
      : plane_(plane),
        queue_(queue),
        t_(t),
        points_(std::move(points)),
        eps_(eps),
        min_points_(min_points),
        labels_(points_.size(), UNVISITED),
        core_(points_.size(), false) {}

  // Label every point with the number of its cluster, or with NOISE.
  const std::vector<int>& cluster() {
    for (int p = 0; p < static_cast<int>(points_.size()); p++) {
      if (labels_[p] != UNVISITED) continue;
      std::optional<std::vector<int>> near = dense_around(p);
      if (!near) {
        labels_[p] = NOISE;  // for now: a cluster found later may still reach it
        plane_.mark(points_[p], "rejected");
        continue;
      }
      // A core point that belongs to no cluster yet starts a new one.
      const int cluster = clusters_;
      clusters_++;
      t_.set("clusters", clusters_);
      labels_[p] = cluster;
      plane_.group(points_[p], cluster);
      claim(*near, cluster);
      while (!queue_.empty()) {
        const int q = queue_.pop();
        plane_.mark(points_[q], "idle");
        near = dense_around(q);
        if (near) claim(*near, cluster);  // a core point: the cluster grows through it
      }
    }
    return labels_;
  }

  bool is_core(int p) const { return core_[p]; }

 private:
  // Count the points within eps of p. With at least min_points, p is a core point: return them. Otherwise nothing.
  std::optional<std::vector<int>> dense_around(int p) {
    const int centre = points_[p];
    const std::string reach = "reach of point " + std::to_string(p);
    plane_.path(reach, circle(plane_.x(centre), plane_.y(centre), eps_), true);
    std::vector<int> near = neighbours(plane_, points_, p, eps_);
    const int count = static_cast<int>(near.size());
    t_.set("neighbours", count);
    if (count < min_points_) {
      plane_.path(reach, {});
      return std::nullopt;
    }
    core_[p] = true;
    return near;
  }

  // The neighbours of a core point belong to its cluster. Those not seen before will be examined in turn.
  void claim(const std::vector<int>& near, int cluster) {
    for (int q : near) {
      if (labels_[q] == NOISE) {
        // Seen before and found not to be a core point: it joins as a border point, and the search stops there.
        labels_[q] = cluster;
        plane_.mark(points_[q], "idle");
        plane_.group(points_[q], cluster);
      } else if (labels_[q] == UNVISITED) {
        labels_[q] = cluster;
        plane_.group(points_[q], cluster);
        plane_.mark(points_[q], "frontier");
        queue_.push(q);
      }
    }
  }

  TracedPlane& plane_;
  TracedQueue& queue_;
  Tracer& t_;
  std::vector<int> points_;
  double eps_;
  int min_points_;
  std::vector<int> labels_;  // the cluster of each point, or NOISE
  std::vector<bool> core_;
  int clusters_ = 0;
};

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("data", input["plane"]);
  std::vector<int> points;
  for (const Json& item : input["points"].as_array()) {
    points.push_back(plane.add(item[0].as_double(), item[1].as_double()));
  }
  TracedQueue queue = t.queue("to visit");
  const double eps = input["eps"].as_double();
  const int min_points = static_cast<int>(input["min_points"].as_int());
  t.set("eps", eps);
  t.set("min_points", min_points);
  Dbscan search(plane, queue, t, points, eps, min_points);
  const std::vector<int>& labels = search.cluster();
  int core = 0;
  int border = 0;
  int noise = 0;
  for (int p = 0; p < static_cast<int>(points.size()); p++) {
    if (search.is_core(p)) {
      core++;
    } else if (labels[p] == NOISE) {
      noise++;
    } else {
      border++;
    }
  }
  t.set("neighbours", Json());
  t.set("core points", core);
  t.set("border points", border);
  t.set("noise points", noise);
}

ALGOVIZ_TOPIC("machine-learning/dbscan", run)

}  // namespace

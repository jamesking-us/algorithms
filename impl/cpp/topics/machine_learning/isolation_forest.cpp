// Isolation forest: cut the plane at random until every point stands alone; the points that are cut off soonest are the anomalies.
//
// Each tree picks a coordinate at random and a cut at random between the smallest and largest value of that
// coordinate, splits the points in two, and carries on in each half. A point far from the rest is likely to be
// separated by one of the first cuts; a point in a dense cluster needs many. The number of cuts it takes, the
// path length, averaged over several trees and compared with what a random point of a sample this size would
// need, gives the anomaly score 2^-(average / c(n)): near 1 for anomalies, near 1/2 or below for ordinary points.
#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr double EULER = 0.5772156649015329;
constexpr double LN2 = 0.6931471805599453;

// c(n): the average path length of an unsuccessful search in a binary search tree of n points.
double average_path(int n) {
  if (n <= 1) return 0.0;
  const double harmonic = fmath::log(n - 1.0) + EULER;
  return 2.0 * harmonic - 2.0 * (n - 1.0) / n;
}

// A region of the plane: x_lo, x_hi, y_lo, y_hi.
using Box = std::array<double, 4>;

class Forest {
 public:
  Forest(TracedPlane& plane, TracedGrid& lengths, const std::vector<int>& points, Prng prng, int max_depth)
      : plane_(plane), lengths_(lengths), points_(points), prng_(prng), max_depth_(max_depth) {}

  // Isolate the points `members` (indices into the data) inside the box.
  void grow(int tree, const std::vector<int>& members, const Box& box, int depth) {
    if (members.size() == 1 || depth == max_depth_) {
      leaf(tree, members, depth);
      return;
    }
    double lo[2];
    double hi[2];
    for (int axis = 0; axis < 2; axis++) {
      lo[axis] = coordinate(members[0], axis);
      hi[axis] = lo[axis];
      for (int i : members) {
        const double value = coordinate(i, axis);
        lo[axis] = std::min(lo[axis], value);
        hi[axis] = std::max(hi[axis], value);
      }
    }
    if (lo[0] == hi[0] && lo[1] == hi[1]) {
      leaf(tree, members, depth);  // identical points: no cut can separate them
      return;
    }
    int axis = prng_.next_int(2);
    if (lo[axis] == hi[axis]) axis = 1 - axis;  // every point has the same value here: cut the other way
    const double cut = lo[axis] + prng_.next_double() * (hi[axis] - lo[axis]);
    draw(axis, cut, box);
    std::vector<int> left;
    std::vector<int> right;
    for (int i : members) {
      if (coordinate(i, axis) < cut) {
        left.push_back(i);
      } else {
        right.push_back(i);
      }
    }
    Box left_box = box;
    Box right_box = box;
    left_box[static_cast<std::size_t>(2 * axis + 1)] = cut;
    right_box[static_cast<std::size_t>(2 * axis)] = cut;
    if (!left.empty()) grow(tree, left, left_box, depth + 1);
    if (!right.empty()) grow(tree, right, right_box, depth + 1);
  }

  // Remove the cuts of the tree just finished.
  void clear() {
    for (int k = 1; k <= cuts_; k++) plane_.path("cut " + std::to_string(k), {});
    cuts_ = 0;
  }

 private:
  double coordinate(int i, int axis) const {
    const int p = points_[static_cast<std::size_t>(i)];
    return axis == 0 ? plane_.x(p) : plane_.y(p);
  }

  // Show the cut as a segment across the box it splits.
  void draw(int axis, double cut, const Box& box) {
    cuts_++;
    std::vector<std::pair<double, double>> ends;
    if (axis == 0) {
      ends = {{cut, box[2]}, {cut, box[3]}};
    } else {
      ends = {{box[0], cut}, {box[1], cut}};
    }
    plane_.path("cut " + std::to_string(cuts_), ends);
  }

  // The points that reached this leaf: their path length is the depth, plus c(size) if several remain.
  void leaf(int tree, const std::vector<int>& members, int depth) {
    const double length = depth + average_path(static_cast<int>(members.size()));
    for (int i : members) {
      plane_.probe(points_[static_cast<std::size_t>(i)]);
      lengths_.set_real(i, tree, length);
    }
  }

  TracedPlane& plane_;
  TracedGrid& lengths_;
  const std::vector<int>& points_;
  Prng prng_;
  int max_depth_;
  int cuts_ = 0;  // cuts drawn in the current tree
};

// Grow the trees, then score every point from its average path length. Returns the scores.
std::vector<double> isolation_forest(TracedPlane& plane, TracedGrid& lengths, Tracer& t, const std::vector<int>& points,
                                     int trees, std::uint64_t seed, int max_depth, double threshold) {
  Forest forest(plane, lengths, points, Prng(seed), max_depth);
  const int n = static_cast<int>(points.size());
  const Box whole = {plane.x_min(), plane.x_max(), plane.y_min(), plane.y_max()};
  std::vector<int> everyone;
  for (int i = 0; i < n; i++) everyone.push_back(i);
  for (int tree = 0; tree < trees; tree++) {
    t.set("tree", tree + 1);
    if (tree > 0) forest.clear();
    forest.grow(tree, everyone, whole, 0);
  }
  const double norm = average_path(n);
  t.set("c(n)", norm);
  std::vector<double> scores;
  for (int i = 0; i < n; i++) {
    double total = 0.0;
    for (int tree = 0; tree < trees; tree++) total += lengths.real_value(i, tree);
    const double mean = total / trees;
    lengths.set_real(i, trees, mean);
    const double score = norm > 0.0 ? fmath::exp(-mean / norm * LN2) : 0.5;
    lengths.set_real(i, trees + 1, score);
    scores.push_back(score);
    if (score > threshold) {
      plane.mark(points[static_cast<std::size_t>(i)], "target");
      lengths.mark(i, trees + 1, "target");
    }
  }
  return scores;
}

void run(const Json& input, Tracer& t) {
  t.legend("target", "Anomaly");
  TracedPlane plane = t.plane("data", input["plane"]);
  std::vector<std::string> names;
  std::vector<int> points;
  for (const Json& item : input["points"].as_array()) {
    names.push_back(std::string(1, static_cast<char>('A' + names.size())));
    points.push_back(plane.add(item[0].as_double(), item[1].as_double(), names.back()));
  }
  const int trees = static_cast<int>(input["trees"].as_int());
  std::vector<std::string> columns;
  for (int k = 0; k < trees; k++) columns.push_back("tree " + std::to_string(k + 1));
  columns.push_back("mean");
  columns.push_back("score");
  TracedGrid lengths = t.table("path lengths", names, columns);
  isolation_forest(plane, lengths, t, points, trees, static_cast<std::uint64_t>(input["seed"].as_int()),
                   static_cast<int>(input["max_depth"].as_int()), input["threshold"].as_double());
}

ALGOVIZ_TOPIC("machine-learning/isolation-forest", run)

}  // namespace

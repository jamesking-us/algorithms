// Support vector machine: the line between two classes with the widest margin, found by sequential minimal optimisation.
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr double TOLERANCE = 0.001;  // stop when no pair of points breaks the optimality conditions by more than this

using Line = std::vector<std::pair<double, double>>;

// Two points on the line w1·x + w2·y + b = level, on opposite edges of the plane. None if there is no line.
Line line(const TracedPlane& plane, double w1, double w2, double b, double level) {
  if (w1 == 0.0 && w2 == 0.0) return {};
  if (std::fabs(w2) >= std::fabs(w1)) {  // closer to horizontal: one end on the left edge, one on the right
    return {
        {plane.x_min(), (level - b - w1 * plane.x_min()) / w2},
        {plane.x_max(), (level - b - w1 * plane.x_max()) / w2},
    };
  }
  return {
      {(level - b - w2 * plane.y_min()) / w1, plane.y_min()},
      {(level - b - w2 * plane.y_max()) / w1, plane.y_max()},
  };
}

// The maximal violating pair: i and j, and the b that each of them asks for.
struct Pair {
  int i, j;
  double high, low;
};

// A linear support vector machine trained in its dual form.
//
// Each point k has a class y_k of +1 or -1 and a multiplier alpha_k between 0 and C, and the
// multipliers always balance: Σ alpha_k·y_k = 0. The line is w·p + b = 0 with
// w = Σ alpha_k·y_k·p_k, so only points with alpha above zero, the support vectors, shape it.
class Machine {
 public:
  Machine(TracedPlane& plane, TracedGrid& alphas, Tracer& t, std::vector<int> points, std::vector<int> signs, double c)
      : plane_(plane),
        alphas_(alphas),
        t_(t),
        points_(std::move(points)),
        signs_(std::move(signs)),
        c_(c),
        alpha_(points_.size(), 0.0),
        markers_(points_.size(), -1) {}

  // Improve the worst pair until no pair breaks the conditions by more than the tolerance. Whether that happened.
  bool train(int max_steps) {
    for (int steps = 0; steps <= max_steps; steps++) {
      const Pair worst = worst_pair();
      if (worst.i >= 0 && worst.j >= 0) b_ = (worst.high + worst.low) / 2.0;  // b halfway between what the two sides ask for
      if (steps > 0) show();
      if (worst.i < 0 || worst.j < 0 || worst.high - worst.low < TOLERANCE) return true;
      if (steps == max_steps) return false;
      t_.set("violation", worst.high - worst.low);
      plane_.pair(points_[worst.i], points_[worst.j]);
      step(worst.i, worst.j, worst.high, worst.low);
      mark_support(worst.i);
      mark_support(worst.j);
    }
    return false;
  }

  int support_vectors() const {
    int count = 0;
    for (double a : alpha_) {
      if (a > 0.0) count++;
    }
    return count;
  }

  // Points on the wrong side of the line, or on it.
  int training_errors() const {
    int wrong = 0;
    for (std::size_t k = 0; k < points_.size(); k++) {
      if (signs_[k] * score(static_cast<int>(k)) <= 0.0) wrong++;
    }
    return wrong;
  }

 private:
  // The kernel: here the plain dot product of two points.
  double dot(int i, int j) const {
    return plane_.x(points_[i]) * plane_.x(points_[j]) + plane_.y(points_[i]) * plane_.y(points_[j]);
  }

  // The b that would put point k exactly on its own margin line: y_k - w·p_k.
  double offset(int k) const { return signs_[k] - (w1_ * plane_.x(points_[k]) + w2_ * plane_.y(points_[k])); }

  // w·p + b for point k: positive on the +1 side of the line.
  double score(int k) const { return w1_ * plane_.x(points_[k]) + w2_ * plane_.y(points_[k]) + b_; }

  // Whether alpha_k·y_k may grow: alpha_k is below C for a +1 point, above 0 for a -1 point.
  bool can_raise(int k) const { return signs_[k] > 0 ? alpha_[k] < c_ : alpha_[k] > 0.0; }

  // Whether alpha_k·y_k may shrink.
  bool can_lower(int k) const { return signs_[k] > 0 ? alpha_[k] > 0.0 : alpha_[k] < c_; }

  // The maximal violating pair: of the points free to move, i asks for the largest b and j for the smallest.
  //
  // At the optimum no point that may be raised asks for more than any point that may be
  // lowered, and b sits between the two. i or j is -1 if there is none.
  Pair worst_pair() const {
    Pair worst{-1, -1, 0.0, 0.0};
    for (int k = 0; k < static_cast<int>(points_.size()); k++) {
      const double value = offset(k);
      if (can_raise(k) && (worst.i < 0 || value > worst.high)) {
        worst.i = k;
        worst.high = value;
      }
      if (can_lower(k) && (worst.j < 0 || value < worst.low)) {
        worst.j = k;
        worst.low = value;
      }
    }
    return worst;
  }

  // Draw the line and the two margin lines, where the score is +1 and -1.
  void show() {
    plane_.path("boundary", line(plane_, w1_, w2_, b_, 0.0), false, std::string("path"));
    plane_.path("margin +1", line(plane_, w1_, w2_, b_, 1.0));
    plane_.path("margin -1", line(plane_, w1_, w2_, b_, -1.0));
  }

  // Put a diamond over point k while it is a support vector, and take it away when it stops being one.
  void mark_support(int k) {
    if (alpha_[k] > 0.0 && markers_[k] < 0) {
      markers_[k] = plane_.add(plane_.x(points_[k]), plane_.y(points_[k]), std::nullopt, "diamond");
      plane_.group(markers_[k], (signs_[k] + 1) / 2);
    } else if (alpha_[k] == 0.0 && markers_[k] >= 0) {
      plane_.remove(markers_[k]);
      markers_[k] = -1;
    }
  }

  // Move alpha_i and alpha_j together, keeping Σ alpha·y = 0, as far as helps and the limits 0 and C allow.
  void step(int i, int j, double high, double low) {
    // Along this direction w changes by d·(p_i - p_j), and the objective is a parabola in d.
    double curvature = dot(i, i) + dot(j, j) - 2.0 * dot(i, j);
    if (curvature <= 0.0) curvature = 1e-12;  // two points in the same place: the objective is a straight line, so go to a limit
    double d = (high - low) / curvature;
    const double room_i = signs_[i] > 0 ? c_ - alpha_[i] : alpha_[i];
    const double room_j = signs_[j] > 0 ? alpha_[j] : c_ - alpha_[j];
    d = std::min({d, room_i, room_j});

    alpha_[i] = alpha_[i] + signs_[i] * d;
    alpha_[j] = alpha_[j] - signs_[j] * d;
    if (d == room_i) alpha_[i] = signs_[i] > 0 ? c_ : 0.0;  // land exactly on the limit
    if (d == room_j) alpha_[j] = signs_[j] > 0 ? 0.0 : c_;
    alphas_.set_real(0, i, alpha_[i]);
    alphas_.set_real(0, j, alpha_[j]);
    w1_ += d * (plane_.x(points_[i]) - plane_.x(points_[j]));
    w2_ += d * (plane_.y(points_[i]) - plane_.y(points_[j]));
  }

  TracedPlane& plane_;
  TracedGrid& alphas_;
  Tracer& t_;
  std::vector<int> points_;
  std::vector<int> signs_;
  double c_;
  std::vector<double> alpha_;
  double w1_ = 0.0;
  double w2_ = 0.0;
  double b_ = 0.0;
  std::vector<int> markers_;  // the diamond over each support vector, or -1
};

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("data", input["plane"]);
  std::vector<int> points;
  std::vector<int> signs;
  std::vector<std::string> columns;
  for (const Json& item : input["points"].as_array()) {
    const int label = static_cast<int>(item[2].as_int());
    const int point = plane.add(item[0].as_double(), item[1].as_double(), std::to_string(points.size() + 1));
    plane.group(point, label);
    points.push_back(point);
    signs.push_back(label == 1 ? 1 : -1);
    columns.push_back(std::to_string(points.size()));
  }
  TracedGrid alphas = t.table("alpha", {"alpha"}, columns);
  t.set("C", input["c"]);

  const int max_steps = static_cast<int>(input["max_steps"].as_int());
  Machine machine(plane, alphas, t, points, signs, input["c"].as_double());
  if (!machine.train(max_steps)) {
    t.note("Stopped at the limit of " + std::to_string(max_steps) + " steps: some pair still breaks the conditions");
  }
  t.set("violation", Json());
  t.set("support vectors", machine.support_vectors());
  t.set("training errors", machine.training_errors());
}

ALGOVIZ_TOPIC("machine-learning/support-vector-machine", run)

}  // namespace

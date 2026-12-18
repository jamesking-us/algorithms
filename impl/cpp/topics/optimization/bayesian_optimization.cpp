// Bayesian optimization: look for the highest point of a function that is expensive to evaluate. Fit a
// Gaussian process to the points tried so far, which gives a mean and an uncertainty everywhere; evaluate
// next where mean plus a multiple of the uncertainty is highest; repeat.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Matrix = std::vector<std::vector<double>>;
using Line = std::vector<std::pair<double, double>>;

struct Bump {
  double centre, width, height;
};

// Newton's method, written out so that every language computes the same digits: start above the root and
// step down until the steps stop getting smaller.
double square_root(double x) {
  if (x <= 0.0) {
    return 0.0;
  }
  double root = x > 1.0 ? x : 1.0;
  while (true) {
    const double closer = 0.5 * (root + x / root);
    if (closer >= root) {
      return root;
    }
    root = closer;
  }
}

// The function being optimised: a sum of bell-shaped bumps, each given as centre, width and height.
double objective(const std::vector<Bump>& bumps, double x) {
  double total = 0.0;
  for (const Bump& bump : bumps) {
    const double z = (x - bump.centre) / bump.width;
    total += bump.height * fmath::exp(-z * z);
  }
  return total;
}

// How strongly the values at two points are expected to agree: signal^2 when they coincide, falling off
// with distance on the scale of `length`.
double kernel(double a, double b, double length, double signal) {
  const double d = (a - b) / length;
  return signal * signal * fmath::exp(-0.5 * d * d);
}

// The lower triangle L with L times its transpose equal to a symmetric positive definite matrix.
Matrix cholesky(const Matrix& matrix) {
  const int n = static_cast<int>(matrix.size());
  Matrix lower(matrix.size(), std::vector<double>(matrix.size(), 0.0));
  for (int i = 0; i < n; i++) {
    for (int j = 0; j <= i; j++) {
      double total = matrix[i][j];
      for (int k = 0; k < j; k++) {
        total -= lower[i][k] * lower[j][k];
      }
      if (i == j) {
        lower[i][j] = square_root(total);
      } else {
        lower[i][j] = total / lower[j][j];
      }
    }
  }
  return lower;
}

// Solve L y = b from the top row down.
std::vector<double> solve_lower(const Matrix& lower, const std::vector<double>& b) {
  const int n = static_cast<int>(b.size());
  std::vector<double> y(b.size(), 0.0);
  for (int i = 0; i < n; i++) {
    double total = b[i];
    for (int k = 0; k < i; k++) {
      total -= lower[i][k] * y[k];
    }
    y[i] = total / lower[i][i];
  }
  return y;
}

// Solve L^T x = y from the bottom row up.
std::vector<double> solve_upper(const Matrix& lower, const std::vector<double>& y) {
  const int n = static_cast<int>(y.size());
  std::vector<double> x(y.size(), 0.0);
  for (int i = n - 1; i >= 0; i--) {
    double total = y[i];
    for (int k = i + 1; k < n; k++) {
      total -= lower[k][i] * x[k];
    }
    x[i] = total / lower[i][i];
  }
  return x;
}

// A Gaussian process fitted to the evaluations so far: a cheap stand-in for the expensive function that
// says, for any x, what the value probably is and how unsure that guess is.
class Surrogate {
 public:
  Surrogate(const std::vector<double>& xs, const std::vector<double>& ys, double length, double signal, double jitter)
      : xs_(xs), length_(length), signal_(signal) {
    const int n = static_cast<int>(xs.size());
    Matrix matrix(xs.size(), std::vector<double>(xs.size(), 0.0));
    for (int i = 0; i < n; i++) {
      for (int j = 0; j < n; j++) {
        matrix[i][j] = kernel(xs[i], xs[j], length, signal);
      }
    }
    for (int i = 0; i < n; i++) {
      matrix[i][i] += jitter;  // keeps the matrix safely positive definite
    }
    lower_ = cholesky(matrix);
    weights_ = solve_upper(lower_, solve_lower(lower_, ys));  // K^-1 y
  }

  // The mean and the standard deviation of the value at x, given the evaluations.
  std::pair<double, double> predict(double x) const {
    std::vector<double> near;
    for (double other : xs_) {
      near.push_back(kernel(x, other, length_, signal_));
    }
    double mean = 0.0;
    for (std::size_t i = 0; i < near.size(); i++) {
      mean += near[i] * weights_[i];
    }
    const std::vector<double> v = solve_lower(lower_, near);
    double variance = signal_ * signal_;
    for (double value : v) {
      variance -= value * value;
    }
    return {mean, square_root(variance)};
  }

 private:
  std::vector<double> xs_;
  double length_, signal_;
  Matrix lower_;
  std::vector<double> weights_;
};

// A number to two decimal places.
std::string two_places(double value) {
  const int hundredths =
      value >= 0.0 ? static_cast<int>(value * 100.0 + 0.5) : static_cast<int>(-value * 100.0 + 0.5);
  const std::string sign = value < 0.0 && hundredths > 0 ? "-" : "";
  return sign + std::to_string(hundredths / 100) + "." + std::to_string(hundredths / 10 % 10) +
         std::to_string(hundredths % 10);
}

// The evaluations paid for so far, and the best of them.
class Search {
 public:
  Search(const std::vector<Bump>& bumps, const std::vector<double>& candidates, TracedPlane& plane, Tracer& t)
      : bumps_(bumps),
        candidates_(candidates),
        plane_(plane),
        t_(t),
        chart_(t.plot("progress", {"best value found"}, "evaluations", "value")),
        tried_(candidates.size(), false) {}

  bool tried(int k) const { return tried_[k]; }
  const std::vector<double>& xs() const { return xs_; }
  const std::vector<double>& ys() const { return ys_; }
  int count() const { return static_cast<int>(xs_.size()); }
  double best_x() const { return best_x_; }
  double best_y() const { return best_y_; }

  // Pay for one evaluation of the function, at candidate k.
  void evaluate(int k) {
    const double value = objective(bumps_, candidates_[k]);
    tried_[k] = true;
    xs_.push_back(candidates_[k]);
    ys_.push_back(value);
    const int point = plane_.add(candidates_[k], value);
    plane_.probe(point);
    plane_.mark(point, "done");
    if (best_point_ == -1 || value > best_y_) {
      if (best_point_ != -1) {
        plane_.mark(best_point_, "done");
      }
      plane_.mark(point, "target");
      best_point_ = point;
      best_x_ = candidates_[k];
      best_y_ = value;
    }
    t_.set("evaluations", count());
    chart_.add("best value found", count(), best_y_);
  }

 private:
  const std::vector<Bump>& bumps_;
  const std::vector<double>& candidates_;
  TracedPlane& plane_;
  Tracer& t_;
  TracedPlot chart_;
  std::vector<bool> tried_;
  std::vector<double> xs_;
  std::vector<double> ys_;
  int best_point_ = -1;
  double best_x_ = 0.0;
  double best_y_ = 0.0;
};

struct Found {
  double x, y;
  int evaluations;
};

// Evaluate the candidates in `start_at`, then choose each next one by the upper confidence bound, up to
// `evaluations` in all. Candidates are `grid` evenly spaced values of x across the plane. Returns the best
// x found, its value and the number of evaluations made.
Found optimize(const std::vector<Bump>& bumps, const std::vector<int>& start_at, int grid, int evaluations,
               double length, double signal, double jitter, double exploration, TracedPlane& plane, Tracer& t) {
  std::vector<double> candidates;
  Line hidden;
  for (int k = 0; k < grid; k++) {
    candidates.push_back(plane.x_min() + (plane.x_max() - plane.x_min()) * k / (grid - 1));
    hidden.push_back({candidates[k], objective(bumps, candidates[k])});
  }
  plane.path("hidden function", hidden, false, "rejected");
  Search search(bumps, candidates, plane, t);
  for (int k : start_at) {
    search.evaluate(k);
  }
  while (search.count() < evaluations && search.count() < grid) {
    const Surrogate surrogate(search.xs(), search.ys(), length, signal, jitter);
    Line mean_line, upper_line, lower_line;
    int choice = -1;
    double choice_bound = 0.0;
    for (int k = 0; k < grid; k++) {
      const auto [mean, deviation] = surrogate.predict(candidates[k]);
      const double bound = mean + exploration * deviation;
      mean_line.push_back({candidates[k], mean});
      upper_line.push_back({candidates[k], bound});
      lower_line.push_back({candidates[k], mean - exploration * deviation});
      if (!search.tried(k) && (choice == -1 || bound > choice_bound)) {
        choice = k;
        choice_bound = bound;
      }
    }
    plane.path("mean", mean_line, false, "path");
    plane.path("upper bound", upper_line, false, "visited");
    plane.path("lower bound", lower_line, false, "visited");
    search.evaluate(choice);
  }
  return {search.best_x(), search.best_y(), search.count()};
}

void run(const Json& input, Tracer& t) {
  t.legend("rejected", "Hidden function");
  t.legend("path", "Surrogate mean");
  t.legend("visited", "Mean plus and minus the weighted uncertainty");
  t.legend("done", "Evaluated");
  t.legend("target", "Best so far");
  TracedPlane plane = t.plane("search", input["plane"]);
  std::vector<Bump> bumps;
  for (const Json& bump : input["bumps"].as_array()) {
    bumps.push_back({bump[0].as_double(), bump[1].as_double(), bump[2].as_double()});
  }
  std::vector<int> start_at;
  for (const Json& k : input["start_at"].as_array()) {
    start_at.push_back(static_cast<int>(k.as_int()));
  }
  const int grid = static_cast<int>(input["grid"].as_int());
  const Found found =
      optimize(bumps, start_at, grid, static_cast<int>(input["evaluations"].as_int()), input["length"].as_double(),
               input["signal"].as_double(), input["jitter"].as_double(), input["exploration"].as_double(), plane, t);
  // For the note only: the true best candidate, by evaluating all of them, which the search cannot afford.
  double top_x = plane.x_min();
  double top_y = objective(bumps, top_x);
  for (int k = 1; k < grid; k++) {
    const double x = plane.x_min() + (plane.x_max() - plane.x_min()) * k / (grid - 1);
    if (objective(bumps, x) > top_y) {
      top_x = x;
      top_y = objective(bumps, x);
    }
  }
  t.note("Best found in " + std::to_string(found.evaluations) + " evaluations: f(" + two_places(found.x) +
         ") = " + two_places(found.y) + ". The highest of all " + std::to_string(grid) + " candidates is f(" +
         two_places(top_x) + ") = " + two_places(top_y));
}

ALGOVIZ_TOPIC("optimization/bayesian-optimization", run)

}  // namespace

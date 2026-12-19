// Double descent: test error falls, peaks where the model can just fit the training points, then falls again.
//
// Noisy samples of a curve are fitted with the first p Legendre polynomials, for growing p. Each fit is the
// least-squares solution of smallest norm: with fewer features than points that is ordinary least squares,
// with more it is the interpolating fit with the smallest weights. It is found by solving the regularised
// normal equations with a ridge term so small that it only decides between the interpolating fits.
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Vector = std::vector<double>;
using Matrix = std::vector<Vector>;

// The curve the data are noisy samples of.
double target(double x) { return fmath::sin(3.0 * x); }

// The first `count` Legendre polynomials at x, by their three-term recurrence.
Vector legendre(double x, int count) {
  Vector values = {1.0, x};
  for (int k = 1; k < count - 1; k++) {
    const std::size_t at = static_cast<std::size_t>(k);
    values.push_back(((2 * k + 1) * x * values[at] - k * values[at - 1]) / (k + 1));
  }
  values.resize(static_cast<std::size_t>(count));
  return values;
}

// Solve a·x = b by Gaussian elimination with partial pivoting. `a` and `b` are overwritten.
Vector solve(Matrix& a, Vector& b) {
  const std::size_t n = b.size();
  for (std::size_t column = 0; column < n; column++) {
    std::size_t pivot = column;
    for (std::size_t row = column + 1; row < n; row++) {
      if (std::fabs(a[row][column]) > std::fabs(a[pivot][column])) pivot = row;
    }
    std::swap(a[column], a[pivot]);
    std::swap(b[column], b[pivot]);
    for (std::size_t row = column + 1; row < n; row++) {
      const double factor = a[row][column] / a[column][column];
      for (std::size_t k = column; k < n; k++) a[row][k] -= factor * a[column][k];
      b[row] -= factor * b[column];
    }
  }
  Vector x(n, 0.0);
  for (std::size_t row = n; row-- > 0;) {
    double total = b[row];
    for (std::size_t k = row + 1; k < n; k++) total -= a[row][k] * x[k];
    x[row] = total / a[row][row];
  }
  return x;
}

// The weights w minimising |features·w - ys|² + ridge·|w|².
//
// As the ridge goes to zero this is the least-squares fit of smallest norm. With no more features than
// points, solve the p by p system (FᵀF + ridge·I)·w = Fᵀy. With more, solve the n by n system
// (F·Fᵀ + ridge·I)·a = y and take w = Fᵀa: the same w, from a smaller and better-behaved system.
Vector fit(const Matrix& features, const Vector& ys, double ridge) {
  const std::size_t n = ys.size();
  const std::size_t p = features[0].size();
  if (p <= n) {
    Matrix gram(p, Vector(p, 0.0));
    Vector right(p, 0.0);
    for (std::size_t i = 0; i < p; i++) {
      for (std::size_t j = 0; j < p; j++) {
        double total = 0.0;
        for (std::size_t k = 0; k < n; k++) total += features[k][i] * features[k][j];
        gram[i][j] = total;
      }
      gram[i][i] += ridge;
      double total = 0.0;
      for (std::size_t k = 0; k < n; k++) total += features[k][i] * ys[k];
      right[i] = total;
    }
    return solve(gram, right);
  }
  Matrix gram(n, Vector(n, 0.0));
  for (std::size_t i = 0; i < n; i++) {
    for (std::size_t j = 0; j < n; j++) {
      double total = 0.0;
      for (std::size_t k = 0; k < p; k++) total += features[i][k] * features[j][k];
      gram[i][j] = total;
    }
    gram[i][i] += ridge;
  }
  Vector right = ys;
  const Vector a = solve(gram, right);
  Vector weights;
  for (std::size_t k = 0; k < p; k++) {
    double total = 0.0;
    for (std::size_t i = 0; i < n; i++) total += features[i][k] * a[i];
    weights.push_back(total);
  }
  return weights;
}

double predict(const Vector& weights, double x) {
  const Vector basis = legendre(x, static_cast<int>(weights.size()));
  double total = 0.0;
  for (std::size_t k = 0; k < weights.size(); k++) total += weights[k] * basis[k];
  return total;
}

double mean_squared_error(const Vector& weights, const Vector& xs, const Vector& ys) {
  double total = 0.0;
  for (std::size_t k = 0; k < xs.size(); k++) {
    const double gap = predict(weights, xs[k]) - ys[k];
    total += gap * gap;
  }
  return total / static_cast<double>(xs.size());
}

// An error in thousandths, to the nearest whole one: small errors would otherwise print with an exponent.
long long thousandths(double x) { return static_cast<long long>(x * 1000.0 + 0.5); }

double clamp(double value, double low, double high) { return value < low ? low : value > high ? high : value; }

void run(const Json& input, Tracer& t) {
  const int count = static_cast<int>(input["points"].as_int());
  const double noise = input["noise"].as_double();
  const double ridge = input["ridge"].as_double();
  const std::vector<int> sizes = input["sizes"].as_int_vector();
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  // Training points evenly spaced, each a sample of the curve plus noise.
  Vector xs;
  Vector ys;
  for (int k = 0; k < count; k++) {
    const double x = count > 1 ? -0.95 + 1.9 * k / (count - 1) : 0.0;
    const double bump = prng.next_gaussian();
    xs.push_back(x);
    ys.push_back(target(x) + noise * bump);
  }
  // Test points: the curve itself, on a fine grid.
  const int grid = static_cast<int>(input["grid"].as_int());
  Vector test_xs;
  Vector test_ys;
  for (int k = 0; k < grid; k++) {
    test_xs.push_back(-1.0 + 2.0 * k / (grid - 1));
    test_ys.push_back(target(test_xs.back()));
  }

  t.legend("done", "The true curve");
  t.legend("target", "The fitted curve");
  TracedPlane plane = t.plane("data", input["plane"]);
  const double low = plane.y_min();
  const double high = plane.y_max();
  std::vector<std::pair<double, double>> truth;
  for (std::size_t k = 0; k < test_xs.size(); k++) truth.emplace_back(test_xs[k], test_ys[k]);
  plane.path("truth", truth, false, "done");
  for (std::size_t k = 0; k < xs.size(); k++) plane.add(xs[k], clamp(ys[k], low, high));
  TracedPlot chart = t.plot("error", {"test", "train"}, "features", "mean squared error");
  t.set("training points", count);

  int worst = 0;
  double worst_error = 0.0;
  double last_error = 0.0;
  for (std::size_t index = 0; index < sizes.size(); index++) {
    const int p = sizes[index];
    Matrix features;
    for (double x : xs) features.push_back(legendre(x, p));
    const Vector weights = fit(features, ys, ridge);
    const double train_error = mean_squared_error(weights, xs, ys);
    const double test_error = mean_squared_error(weights, test_xs, test_ys);
    t.set("features", p);
    // A fit that leaves the picture is drawn along its edge.
    std::vector<std::pair<double, double>> curve;
    for (double x : test_xs) curve.emplace_back(x, clamp(predict(weights, x), low, high));
    plane.path("fit", curve, false, "target");
    chart.add("train", p, train_error);
    chart.add("test", p, test_error);
    if (p == count) {
      const std::string lead = std::to_string(p) + " features for " + std::to_string(count) + " points: ";
      if (ridge > 1e-6) {
        t.note(lead + "the fit could reach every point, but the ridge makes the weights that takes too costly");
      } else if (noise == 0.0) {
        t.note(lead + "one fit passes through them all, and with no noise in the points it lies on the curve");
      } else {
        t.note(lead + "the fit must pass through every noisy point, and only one fit can");
      }
    }
    if (index == 0 || test_error > worst_error) {
      worst = p;
      worst_error = test_error;
    }
    last_error = test_error;
  }

  t.set("worst test error at features", worst);
  t.set("worst test error x 1000", thousandths(worst_error));
  t.set("last test error x 1000", thousandths(last_error));
  if (worst_error > 10.0 * last_error && count - 2 <= worst && worst <= count + 2) {
    t.note("Test error peaks at " + std::to_string(worst) + " features, where the model can only just fit the " +
           std::to_string(count) + " points, and falls again beyond");
  } else {
    t.note("No peak stands out near " + std::to_string(count) + " features in this sweep");
  }
}

ALGOVIZ_TOPIC("machine-learning/double-descent", run)

}  // namespace

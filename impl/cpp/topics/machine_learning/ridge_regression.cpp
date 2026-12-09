// Ridge and lasso regression: least squares with a price on large coefficients, fitted for a range of prices.
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int SAMPLES = 41;

using Matrix = std::vector<std::vector<double>>;
using Line = std::vector<std::pair<double, double>>;

// 1, x, x², ..., x^degree: a polynomial in x is a linear model in these.
std::vector<double> features(double x, int degree) {
  std::vector<double> row = {1.0};
  for (int d = 0; d < degree; d++) row.push_back(row.back() * x);
  return row;
}

// 10^exponent by repeated multiplication or division, the same way in every language.
double power_of_ten(int exponent) {
  double value = 1.0;
  for (int k = 0; k < exponent; k++) value *= 10.0;
  for (int k = 0; k < -exponent; k++) value /= 10.0;
  return value;
}

// Solve a·w = b by Gaussian elimination with partial pivoting. `a` and `b` are overwritten.
std::vector<double> solve(Matrix& a, std::vector<double>& b) {
  const int n = static_cast<int>(b.size());
  for (int col = 0; col < n; col++) {
    int pivot = col;
    for (int r = col + 1; r < n; r++) {
      if (std::fabs(a[r][col]) > std::fabs(a[pivot][col])) pivot = r;
    }
    std::swap(a[col], a[pivot]);
    std::swap(b[col], b[pivot]);
    for (int r = col + 1; r < n; r++) {
      const double factor = a[r][col] / a[col][col];
      for (int c = col; c < n; c++) a[r][c] -= factor * a[col][c];
      b[r] -= factor * b[col];
    }
  }
  std::vector<double> w(n, 0.0);
  for (int r = n - 1; r >= 0; r--) {
    double total = b[r];
    for (int c = r + 1; c < n; c++) total -= a[r][c] * w[c];
    w[r] = total / a[r][r];
  }
  return w;
}

// Minimise ½·Σ(y - w·row)² + ½·penalty·Σ w_j² (j ≥ 1) exactly, by solving (XᵀX + penalty·I')·w = Xᵀy.
// I' is the identity with a 0 for the intercept: the intercept is not shrunk.
std::vector<double> fit_ridge(const Matrix& rows, const std::vector<double>& ys, double penalty) {
  const int size = static_cast<int>(rows[0].size());
  Matrix a(size, std::vector<double>(size, 0.0));
  std::vector<double> b(size, 0.0);
  for (int j = 0; j < size; j++) {
    for (int k = 0; k < size; k++) {
      for (size_t i = 0; i < rows.size(); i++) a[j][k] += rows[i][j] * rows[i][k];
    }
    for (size_t i = 0; i < rows.size(); i++) b[j] += rows[i][j] * ys[i];
    if (j > 0) a[j][j] += penalty;
  }
  return solve(a, b);
}

// Move value towards zero by amount, stopping at zero.
double soft_threshold(double value, double amount) {
  if (value > amount) return value - amount;
  if (value < -amount) return value + amount;
  return 0.0;
}

// Minimise ½·Σ(y - w·row)² + penalty·Σ|w_j| (j ≥ 1) by coordinate descent.
// Each coordinate in turn is set to its best value with the others held fixed; for the
// penalised ones that is the least-squares value pulled towards zero, and exactly zero if it
// is small. Sweeps stop when no coefficient moves by more than 1e-12.
std::vector<double> fit_lasso(const Matrix& rows, const std::vector<double>& ys, double penalty, int sweeps) {
  const int size = static_cast<int>(rows[0].size());
  std::vector<double> w(size, 0.0);
  std::vector<double> residuals = ys;  // what the current coefficients leave unexplained
  for (int sweep = 0; sweep < sweeps; sweep++) {
    double largest = 0.0;
    for (int j = 0; j < size; j++) {
      // rho: how well column j explains what the other coefficients leave over.
      double rho = 0.0;
      double norm = 0.0;
      for (size_t i = 0; i < rows.size(); i++) {
        rho += rows[i][j] * (residuals[i] + rows[i][j] * w[j]);
        norm += rows[i][j] * rows[i][j];
      }
      if (norm == 0.0) continue;
      const double updated = j == 0 ? rho / norm : soft_threshold(rho, penalty) / norm;
      const double change = updated - w[j];
      for (size_t i = 0; i < rows.size(); i++) residuals[i] -= rows[i][j] * change;
      largest = std::max(largest, std::fabs(change));
      w[j] = updated;
    }
    if (largest < 1e-12) break;
  }
  return w;
}

// The polynomial at x, by Horner's rule.
double evaluate(const std::vector<double>& w, double x) {
  double value = 0.0;
  for (int j = static_cast<int>(w.size()) - 1; j >= 0; j--) value = value * x + w[j];
  return value;
}

Line curve(const TracedPlane& plane, const std::vector<double>& w) {
  Line line;
  for (int s = 0; s < SAMPLES; s++) {
    const double x = plane.x_min() + (plane.x_max() - plane.x_min()) * s / (SAMPLES - 1);
    line.emplace_back(x, evaluate(w, x));
  }
  return line;
}

// Fit once for each penalty 10^e, from the smallest. Return the coefficients of every fit.
Matrix regularised_fits(TracedPlane& plane, TracedGrid& table, TracedPlot& chart, Tracer& t,
                        const std::vector<double>& xs, const std::vector<double>& ys, int degree,
                        const std::string& kind, const std::vector<int>& exponents, int sweeps) {
  Matrix rows;
  for (double x : xs) rows.push_back(features(x, degree));
  Matrix fits;
  for (int f = 0; f < static_cast<int>(exponents.size()); f++) {
    const double penalty = power_of_ten(exponents[f]);
    t.set("lambda", penalty);
    std::vector<double> w = kind == "ridge" ? fit_ridge(rows, ys, penalty) : fit_lasso(rows, ys, penalty, sweeps);
    fits.push_back(w);
    for (int j = 0; j <= degree; j++) table.set_real(f, j, w[j]);
    for (int j = 1; j <= degree; j++) chart.add("w" + std::to_string(j), exponents[f], w[j]);
    plane.path("fit", curve(plane, w), false, std::string("path"));
    double error = 0.0;
    for (size_t i = 0; i < xs.size(); i++) {
      const double miss = ys[i] - evaluate(w, xs[i]);
      error += miss * miss;
    }
    t.set("training error", error / static_cast<double>(xs.size()));
  }
  return fits;
}

void run(const Json& input, Tracer& t) {
  t.legend("path", "Fit");
  TracedPlane plane = t.plane("data", input["plane"]);
  std::vector<double> xs;
  std::vector<double> ys;
  for (const Json& item : input["points"].as_array()) {
    plane.add(item[0].as_double(), item[1].as_double());
    xs.push_back(item[0].as_double());
    ys.push_back(item[1].as_double());
  }
  const int degree = static_cast<int>(input["degree"].as_int());
  std::vector<int> exponents;
  for (const Json& e : input["exponents"].as_array()) exponents.push_back(static_cast<int>(e.as_int()));
  std::vector<std::string> row_labels;
  for (int e : exponents) row_labels.push_back("10^" + std::to_string(e));
  std::vector<std::string> col_labels;
  for (int j = 0; j <= degree; j++) col_labels.push_back("w" + std::to_string(j));
  TracedGrid table = t.table("coefficients", row_labels, col_labels);
  std::vector<std::string> series;
  for (int j = 1; j <= degree; j++) series.push_back("w" + std::to_string(j));
  TracedPlot chart = t.plot("shrinkage", series, "log10 lambda", "coefficient");
  const std::string kind = input["kind"].as_string();
  t.set("penalty", kind);
  regularised_fits(plane, table, chart, t, xs, ys, degree, kind, exponents, static_cast<int>(input["sweeps"].as_int()));
}

ALGOVIZ_TOPIC("machine-learning/ridge-regression", run)

}  // namespace

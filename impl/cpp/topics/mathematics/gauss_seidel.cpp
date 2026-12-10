// Jacobi and Gauss-Seidel iteration: solve Ax = b by solving each equation for its own unknown, over and over.
//
// Equation i gives x_i = (b_i − Σ_(j≠i) a_ij·x_j) / a_ii. Jacobi computes every new x_i from the previous
// sweep's values; Gauss-Seidel uses each new value as soon as it has it, so later equations in the same
// sweep already see it. Both converge when the matrix is strictly diagonally dominant, and Gauss-Seidel
// also whenever it is symmetric positive definite; Gauss-Seidel is usually about twice as fast.
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int JACOBI = 0;  // the columns of the table of unknowns
const int GAUSS_SEIDEL = 1;
const std::array<std::string, 2> NAMES = {"Jacobi", "Gauss-Seidel"};

using Matrix = std::vector<std::vector<double>>;
using Vector = std::vector<double>;

// The largest |b_i − (Ax)_i|: how far x is from satisfying the worst of the equations.
double residual(const Matrix& a, const Vector& b, const Vector& x) {
  double worst = 0.0;
  for (std::size_t i = 0; i < b.size(); i++) {
    double total = b[i];
    for (std::size_t j = 0; j < b.size(); j++) {
      total -= a[i][j] * x[j];
    }
    worst = std::max(worst, std::fabs(total));
  }
  return worst;
}

// One Jacobi sweep: every new value is computed from the old ones, and only then are they all written.
Vector jacobi_sweep(const Matrix& a, const Vector& b, TracedGrid& x) {
  const int n = static_cast<int>(b.size());
  Vector next(b.size(), 0.0);
  for (int i = 0; i < n; i++) {
    double total = b[i];
    for (int j = 0; j < n; j++) {
      if (j != i) {
        const double known = x.get_real(j, JACOBI);  // last sweep's value, even if x_j has a new one already
        total -= a[i][j] * known;
      }
    }
    next[i] = total / a[i][i];
  }
  for (int i = 0; i < n; i++) {
    x.set_real(i, JACOBI, next[i]);
  }
  return next;
}

// One Gauss-Seidel sweep: each new value is written at once, and the equations after it use it.
Vector gauss_seidel_sweep(const Matrix& a, const Vector& b, TracedGrid& x, TracedPlane* plane) {
  const int n = static_cast<int>(b.size());
  Vector next(b.size(), 0.0);
  for (int i = 0; i < n; i++) {
    double total = b[i];
    for (int j = 0; j < n; j++) {
      if (j != i) {
        const double known = x.get_real(j, GAUSS_SEIDEL);  // the newest value of x_j
        total -= a[i][j] * known;
      }
    }
    next[i] = total / a[i][i];
    x.set_real(i, GAUSS_SEIDEL, next[i]);
    if (plane != nullptr) {  // one unknown changes at a time: a step parallel to an axis
      plane->extend("Gauss-Seidel", x.real_value(0, GAUSS_SEIDEL), x.real_value(1, GAUSS_SEIDEL));
    }
  }
  return next;
}

// Run both methods side by side from the values in x, until each satisfies every equation to within
// tolerance or max_iterations sweeps have been made. Return the sweeps each needed, or −1 if it did not converge.
std::array<int, 2> iterate(const Matrix& a, const Vector& b, TracedGrid& x, TracedPlot& chart, TracedPlane* plane,
                           double tolerance, int max_iterations, Tracer& t) {
  const int n = static_cast<int>(b.size());
  std::array<Vector, 2> values;
  for (int method : {JACOBI, GAUSS_SEIDEL}) {
    for (int i = 0; i < n; i++) {
      values[method].push_back(x.real_value(i, method));
    }
  }
  std::array<bool, 2> running = {true, true};
  std::array<int, 2> sweeps = {-1, -1};
  for (int method : {JACOBI, GAUSS_SEIDEL}) {
    chart.add(NAMES[method], 0, residual(a, b, values[method]));
  }
  for (int k = 1; k <= max_iterations; k++) {
    t.set("iteration", k);
    for (int method : {JACOBI, GAUSS_SEIDEL}) {
      if (!running[method]) {
        continue;
      }
      if (method == JACOBI) {
        values[method] = jacobi_sweep(a, b, x);
        if (plane != nullptr) {  // every unknown changes at once: a diagonal step
          plane->extend("Jacobi", values[method][0], values[method][1]);
        }
      } else {
        values[method] = gauss_seidel_sweep(a, b, x, plane);
      }
      const double error = residual(a, b, values[method]);
      chart.add(NAMES[method], k, error);
      if (error <= tolerance) {
        running[method] = false;
        sweeps[method] = k;
        for (int i = 0; i < n; i++) {
          x.mark(i, method, "done");
        }
        t.note(NAMES[method] + " satisfies every equation to within the tolerance after " + std::to_string(k) +
               " sweeps");
      }
    }
    if (!running[JACOBI] && !running[GAUSS_SEIDEL]) {
      return sweeps;
    }
  }
  for (int method : {JACOBI, GAUSS_SEIDEL}) {
    if (running[method]) {
      for (int i = 0; i < n; i++) {
        x.mark(i, method, "rejected");
      }
      t.note(NAMES[method] + " has not converged after " + std::to_string(max_iterations) + " sweeps");
    }
  }
  return sweeps;
}

// The two ends, at the edges of the plane, of the line a·x + b·y = rhs that equation row describes.
std::vector<std::pair<double, double>> equation_line(const Vector& row, double rhs, const TracedPlane& plane) {
  if (std::fabs(row[1]) >= std::fabs(row[0])) {
    return {{plane.x_min(), (rhs - row[0] * plane.x_min()) / row[1]},
            {plane.x_max(), (rhs - row[0] * plane.x_max()) / row[1]}};
  }
  return {{(rhs - row[1] * plane.y_min()) / row[0], plane.y_min()},
          {(rhs - row[1] * plane.y_max()) / row[0], plane.y_max()}};
}

void run(const Json& input, Tracer& t) {
  const Json& matrix = input["matrix"];
  const int n = static_cast<int>(input["b"].size());
  Matrix a;
  Vector b;
  Json::Array rows;
  std::vector<std::string> unknowns;
  Json::Array row_labels;
  Json::Array col_labels;
  for (int i = 0; i < n; i++) {
    Vector row;
    Json::Array augmented;
    for (int j = 0; j < n; j++) {
      row.push_back(matrix[i][j].as_double());
      augmented.push_back(matrix[i][j]);
    }
    augmented.push_back(input["b"][i]);
    a.push_back(row);
    b.push_back(input["b"][i].as_double());
    rows.push_back(Json(augmented));
    unknowns.push_back("x" + std::to_string(i + 1));
    row_labels.push_back(Json(std::to_string(i + 1)));
    col_labels.push_back(Json("x" + std::to_string(i + 1)));
  }
  col_labels.push_back(Json("b"));
  t.grid("equations", Json(Json::Object{{"values", Json(rows)},
                                       {"row_labels", Json(row_labels)},
                                       {"col_labels", Json(col_labels)}}));
  TracedGrid x = t.table("x", unknowns, {NAMES[0], NAMES[1]});
  TracedPlot chart = t.plot("residual", {NAMES[0], NAMES[1]}, "sweep", "largest residual");
  const Json& start = input["start"];
  std::optional<TracedPlane> plane;
  if (n == 2 && input.contains("plane")) {
    t.legend("frontier", "Jacobi");
    t.legend("path", "Gauss-Seidel");
    plane.emplace(t.plane("iterates", input["plane"]));
    for (int i = 0; i < n; i++) {
      plane->path("equation " + std::to_string(i + 1), equation_line(a[i], b[i], *plane));
    }
    plane->path("Jacobi", {{start[0].as_double(), start[1].as_double()}}, false, "frontier");
    plane->path("Gauss-Seidel", {{start[0].as_double(), start[1].as_double()}}, false, "path");
  }
  for (int i = 0; i < n; i++) {
    for (int method : {JACOBI, GAUSS_SEIDEL}) {
      x.set_real(i, method, start[i].as_double());
    }
  }
  iterate(a, b, x, chart, plane ? &*plane : nullptr, input["tolerance"].as_double(),
          static_cast<int>(input["max_iterations"].as_int()), t);
}

ALGOVIZ_TOPIC("mathematics/gauss-seidel", run)

}  // namespace

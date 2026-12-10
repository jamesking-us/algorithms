// QR decomposition by Gram-Schmidt: factor A into Q, whose columns are orthonormal, times an upper triangle R.
//
// Take the columns of A in order. Scale the first to length 1: that is q1, and its old length is r11.
// Subtract from every later column its component along q1, recording the amounts in the first row of R.
// What is left of the second column is perpendicular to q1; scale it to length 1 for q2, and so on. This
// is the modified form, which removes each q from the remaining columns as soon as it is known, and loses
// less orthogonality to rounding than the classical form, which projects each column onto all earlier q
// at once.
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const double EPSILON = 1e-9;  // a column shorter than this, once the earlier directions are removed, counts as zero

// The square root by Newton's iteration.
//
// Written out, with a fixed number of steps, so that all four languages of this site compute
// exactly the same digits. In your own code, call the library's sqrt.
double square_root(double value) {
  if (value <= 0.0) return 0.0;
  double root = (value + 1.0) / 2.0;  // never below the true root
  for (int step = 0; step < 60; step++) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

// Draw column k of q as an arrow from the origin (only when the columns live in the plane).
void show_column(TracedPlane* plane, const TracedGrid& q, int k, const std::string& state) {
  if (plane != nullptr) {
    plane->path("column " + std::to_string(k + 1), {{0.0, 0.0}, {q.real_value(0, k), q.real_value(1, k)}}, false,
                state);
  }
}

// Factor in place: q holds A on entry and Q on return, and r receives R.
//
// Return false if the columns are linearly dependent, so that some column has nothing left once the
// directions before it are removed.
bool gram_schmidt(TracedGrid& q, TracedGrid& r, TracedPlane* plane, Tracer& t) {
  const int m = q.rows();
  const int n = q.cols();
  for (int k = 0; k < n; k++) {
    // The length of what is left of column k.
    double total = 0.0;
    for (int i = 0; i < m; i++) {
      const double entry = q.get_real(i, k);
      total += entry * entry;
    }
    const double length = square_root(total);
    r.set_real(k, k, length);
    if (length < EPSILON) {
      r.mark(k, k, "rejected");
      t.note("Column " + std::to_string(k + 1) +
             " is a combination of the columns before it: nothing is left to scale");
      return false;
    }
    for (int i = 0; i < m; i++) {
      const double entry = q.get_real(i, k);
      q.set_real(i, k, entry / length);
    }
    for (int i = 0; i < m; i++) {
      q.mark(i, k, "done");
    }
    show_column(plane, q, k, "done");
    // Remove the direction q_k from every later column, recording how much of it each had.
    for (int j = k + 1; j < n; j++) {
      double dot = 0.0;
      for (int i = 0; i < m; i++) {
        const double unit = q.real_value(i, k);
        const double entry = q.get_real(i, j);
        dot += unit * entry;
      }
      r.set_real(k, j, dot);
      for (int i = 0; i < m; i++) {
        const double unit = q.real_value(i, k);
        const double entry = q.real_value(i, j);
        q.set_real(i, j, entry - dot * unit);
      }
      show_column(plane, q, j, "active");
    }
  }
  return true;
}

// Fill product with QᵀQ, which is the identity when the columns of Q are orthonormal; return the largest
// distance of any entry from the identity's.
double check_orthonormal(const TracedGrid& q, TracedGrid& product) {
  const int m = q.rows();
  const int n = q.cols();
  double worst = 0.0;
  for (int a = 0; a < n; a++) {
    for (int b = 0; b < n; b++) {
      double dot = 0.0;
      for (int i = 0; i < m; i++) {
        dot += q.real_value(i, a) * q.real_value(i, b);
      }
      product.set_real(a, b, dot);
      const double expected = a == b ? 1.0 : 0.0;
      worst = std::max(worst, std::fabs(dot - expected));
    }
  }
  return worst;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Orthonormal");
  const Json& matrix = input["matrix"];
  const int m = static_cast<int>(matrix.size());
  const int n = static_cast<int>(matrix[0].size());
  std::vector<std::string> columns;
  Json::Array row_list;
  Json::Array column_list;
  for (int i = 0; i < m; i++) {
    row_list.push_back(Json(std::to_string(i + 1)));
  }
  for (int j = 0; j < n; j++) {
    columns.push_back(std::to_string(j + 1));
    column_list.push_back(Json(std::to_string(j + 1)));
  }
  const Json spec(Json::Object{{"values", matrix}, {"row_labels", Json(row_list)}, {"col_labels", Json(column_list)}});
  t.grid("A", spec);
  TracedGrid q = t.grid("Q", spec);
  TracedGrid r = t.table("R", columns, columns);
  for (int i = 0; i < n; i++) {
    for (int j = 0; j < i; j++) {
      r.set_real(i, j, 0.0);  // R is upper triangular: nothing below the diagonal
    }
  }
  std::optional<TracedPlane> plane;
  if (m == 2 && input.contains("plane")) {
    plane.emplace(t.plane("columns", input["plane"]));
    for (int j = 0; j < n; j++) {
      plane->path("A column " + std::to_string(j + 1), {{0.0, 0.0}, {matrix[0][j].as_double(), matrix[1][j].as_double()}});
      show_column(&*plane, q, j, "active");
    }
  }
  if (gram_schmidt(q, r, plane ? &*plane : nullptr, t)) {
    TracedGrid product = t.table("QᵀQ", columns, columns);
    const double worst = check_orthonormal(q, product);
    t.set("largest error in QᵀQ", worst);
    t.note("QᵀQ is the identity: the columns of Q are orthonormal, and A = QR");
  }
}

ALGOVIZ_TOPIC("mathematics/qr-decomposition", run)

}  // namespace

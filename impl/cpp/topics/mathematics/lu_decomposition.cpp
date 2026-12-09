// LU decomposition: factor a matrix into a lower and an upper triangle once, then solve with it by substitution.
//
// Doolittle's form with partial pivoting: elimination turns A into the upper triangle U, the multiplier
// used to clear each entry is kept in the lower triangle L, and the rows are reordered so that each pivot
// is the largest available. Then PA = LU, and Ax = b is solved as Ly = Pb (forward substitution) followed
// by Ux = y (back substitution). A second right-hand side costs only the two substitutions.
#include <cmath>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const double EPSILON = 1e-9;  // a pivot smaller than this counts as zero

// Exchange the first `columns` entries of rows a and b.
void swap_rows(TracedGrid& m, int a, int b, int columns) {
  for (int j = 0; j < columns; j++) {
    const double upper = m.real_value(a, j);
    const double lower = m.real_value(b, j);
    m.set_real(a, j, lower);
    m.set_real(b, j, upper);
  }
}

// Factor in place: u holds A on entry and U on return, l receives L, and order[i] is the equation now in row i.
// Return false if the matrix is singular (no pivot can be found for some column).
bool decompose(TracedGrid& u, TracedGrid& l, TracedArray& order, Tracer& t) {
  const int n = u.rows();
  for (int i = 0; i < n; i++) {
    l.set_real(i, i, 1.0);  // Doolittle's choice: L has ones on its diagonal
  }
  for (int k = 0; k < n; k++) {
    // Partial pivoting: of the entries in column k on or below the diagonal, take the largest in size.
    int pivot_row = k;
    double largest = std::fabs(u.get_real(k, k));
    for (int i = k + 1; i < n; i++) {
      const double size = std::fabs(u.get_real(i, k));
      if (size > largest) {
        pivot_row = i;
        largest = size;
      }
    }
    if (largest < EPSILON) {
      for (int i = k; i < n; i++) {
        u.mark(i, k, "rejected");
      }
      t.note("Column " + std::to_string(k + 1) +
             " has no usable pivot: the matrix is singular and has no LU factors with a nonzero diagonal");
      return false;
    }
    if (pivot_row != k) {
      t.note("Swap rows " + std::to_string(k + 1) + " and " + std::to_string(pivot_row + 1) +
             ", in U and in the part of L already filled");
      swap_rows(u, k, pivot_row, n);
      swap_rows(l, k, pivot_row, k);
      order.swap(k, pivot_row);
    }
    u.mark(k, k, "pivot");
    const double pivot = u.real_value(k, k);
    // Clear column k below the pivot, and remember each multiplier in L.
    for (int i = k + 1; i < n; i++) {
      const double factor = u.get_real(i, k) / pivot;
      l.set_real(i, k, factor);
      for (int j = k + 1; j < n; j++) {
        const double above = u.get_real(k, j);
        const double here = u.get_real(i, j);
        u.set_real(i, j, here - factor * above);
      }
      u.set_real(i, k, 0.0);
    }
    u.mark(k, k, "done");
  }
  return true;
}

// Solve with the factors. vectors has columns b, Pb, y and x, one row per equation; b is filled in.
std::vector<double> solve(TracedGrid& u, TracedGrid& l, TracedArray& order, TracedGrid& vectors) {
  const int n = u.rows();
  for (int i = 0; i < n; i++) {
    const int source = order.get(i) - 1;
    const double entry = vectors.get_real(source, 0);
    vectors.set_real(i, 1, entry);  // Pb: b in the pivoted order
  }
  // Forward substitution, Ly = Pb, top row first. L has ones on its diagonal, so nothing is divided.
  for (int i = 0; i < n; i++) {
    double total = vectors.get_real(i, 1);
    for (int j = 0; j < i; j++) {
      const double entry = l.get_real(i, j);
      const double known = vectors.get_real(j, 2);
      total -= entry * known;
    }
    vectors.set_real(i, 2, total);
  }
  // Back substitution, Ux = y, bottom row first.
  std::vector<double> x(static_cast<std::size_t>(n), 0.0);
  for (int i = n - 1; i >= 0; i--) {
    double total = vectors.get_real(i, 2);
    for (int j = i + 1; j < n; j++) {
      const double entry = u.get_real(i, j);
      const double known = vectors.get_real(j, 3);
      total -= entry * known;
    }
    x[i] = total / u.get_real(i, i);
    vectors.set_real(i, 3, x[i]);
    vectors.mark(i, 3, "done");
  }
  return x;
}

void run(const Json& input, Tracer& t) {
  const Json& matrix = input["matrix"];
  const int n = static_cast<int>(matrix.size());
  std::vector<std::string> labels;
  Json::Array label_list;
  std::vector<int> equations;
  for (int i = 0; i < n; i++) {
    labels.push_back(std::to_string(i + 1));
    label_list.push_back(Json(std::to_string(i + 1)));
    equations.push_back(i + 1);
  }
  TracedGrid u = t.grid("U", Json(Json::Object{{"values", matrix},
                                               {"row_labels", Json(label_list)},
                                               {"col_labels", Json(label_list)}}));
  TracedGrid l = t.table("L", labels, labels);
  TracedArray order = t.array("order", equations);
  TracedGrid vectors = t.table("vectors", labels, {"b", "Pb", "y", "x"});
  for (int i = 0; i < n; i++) {
    vectors.set_real(i, 0, input["b"][i].as_double());
  }
  if (decompose(u, l, order, t)) {
    solve(u, l, order, vectors);
  }
}

ALGOVIZ_TOPIC("mathematics/lu-decomposition", run)

}  // namespace

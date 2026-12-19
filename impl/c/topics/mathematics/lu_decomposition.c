// LU decomposition: factor a matrix into a lower and an upper triangle once, then solve with it by substitution.
//
// Doolittle's form with partial pivoting: elimination turns A into the upper triangle U, the multiplier
// used to clear each entry is kept in the lower triangle L, and the rows are reordered so that each pivot
// is the largest available. Then PA = LU, and Ax = b is solved as Ly = Pb (forward substitution) followed
// by Ux = y (back substitution). A second right-hand side costs only the two substitutions.
#include <math.h>
#include <stdbool.h>

#include "algoviz/topic.h"

static const double EPSILON = 1e-9;  // a pivot smaller than this counts as zero

// Exchange the first `columns` entries of rows a and b.
static void swap_rows(AvGrid *m, int a, int b, int columns) {
  for (int j = 0; j < columns; j++) {
    const double upper = av_grid_real_value(m, a, j);
    const double lower = av_grid_real_value(m, b, j);
    av_grid_set_real(m, a, j, lower);
    av_grid_set_real(m, b, j, upper);
  }
}

// Factor in place: u holds A on entry and U on return, l receives L, and order[i] is the equation now in row i.
// Return false if the matrix is singular (no pivot can be found for some column).
static bool decompose(AvGrid *u, AvGrid *l, AvArray *order, AvTracer *t) {
  const int n = av_grid_rows(u);
  for (int i = 0; i < n; i++) {
    av_grid_set_real(l, i, i, 1.0);  // Doolittle's choice: L has ones on its diagonal
  }
  for (int k = 0; k < n; k++) {
    // Partial pivoting: of the entries in column k on or below the diagonal, take the largest in size.
    int pivot_row = k;
    double largest = fabs(av_grid_get_real(u, k, k));
    for (int i = k + 1; i < n; i++) {
      const double size = fabs(av_grid_get_real(u, i, k));
      if (size > largest) {
        pivot_row = i;
        largest = size;
      }
    }
    if (largest < EPSILON) {
      for (int i = k; i < n; i++) {
        av_grid_mark(u, i, k, "rejected");
      }
      av_notef(t, "Column %d has no usable pivot: the matrix is singular and has no LU factors with a nonzero diagonal",
               k + 1);
      return false;
    }
    if (pivot_row != k) {
      av_notef(t, "Swap rows %d and %d, in U and in the part of L already filled", k + 1, pivot_row + 1);
      swap_rows(u, k, pivot_row, n);
      swap_rows(l, k, pivot_row, k);
      av_array_swap(order, k, pivot_row);
    }
    av_grid_mark(u, k, k, "pivot");
    const double pivot = av_grid_real_value(u, k, k);
    // Clear column k below the pivot, and remember each multiplier in L.
    for (int i = k + 1; i < n; i++) {
      const double factor = av_grid_get_real(u, i, k) / pivot;
      av_grid_set_real(l, i, k, factor);
      for (int j = k + 1; j < n; j++) {
        const double above = av_grid_get_real(u, k, j);
        const double here = av_grid_get_real(u, i, j);
        av_grid_set_real(u, i, j, here - factor * above);
      }
      av_grid_set_real(u, i, k, 0.0);
    }
    av_grid_mark(u, k, k, "done");
  }
  return true;
}

// Solve with the factors. vectors has columns b, Pb, y and x, one row per equation; b is filled in.
static double *solve(AvGrid *u, AvGrid *l, AvArray *order, AvGrid *vectors) {
  const int n = av_grid_rows(u);
  for (int i = 0; i < n; i++) {
    const int source = av_array_get(order, i) - 1;
    const double entry = av_grid_get_real(vectors, source, 0);
    av_grid_set_real(vectors, i, 1, entry);  // Pb: b in the pivoted order
  }
  // Forward substitution, Ly = Pb, top row first. L has ones on its diagonal, so nothing is divided.
  for (int i = 0; i < n; i++) {
    double total = av_grid_get_real(vectors, i, 1);
    for (int j = 0; j < i; j++) {
      const double entry = av_grid_get_real(l, i, j);
      const double known = av_grid_get_real(vectors, j, 2);
      total -= entry * known;
    }
    av_grid_set_real(vectors, i, 2, total);
  }
  // Back substitution, Ux = y, bottom row first.
  double *x = AV_NEW(double, n);
  for (int i = n - 1; i >= 0; i--) {
    double total = av_grid_get_real(vectors, i, 2);
    for (int j = i + 1; j < n; j++) {
      const double entry = av_grid_get_real(u, i, j);
      const double known = av_grid_get_real(vectors, j, 3);
      total -= entry * known;
    }
    x[i] = total / av_grid_get_real(u, i, i);
    av_grid_set_real(vectors, i, 3, x[i]);
    av_grid_mark(vectors, i, 3, "done");
  }
  return x;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *matrix = av_get(input, "matrix");
  const int n = av_len(matrix);
  const char **labels = AV_NEW(const char *, n);
  AvJson *label_list = av_json_array();
  int *equations = AV_NEW(int, n);
  for (int i = 0; i < n; i++) {
    labels[i] = av_format("%d", i + 1);
    av_json_push(label_list, av_str(labels[i]));
    equations[i] = i + 1;
  }
  AvJson *spec = av_json_object();
  av_json_put(spec, "values", av_json(matrix));
  av_json_put(spec, "row_labels", av_json(label_list));
  av_json_put(spec, "col_labels", av_json(label_list));
  AvGrid *u = av_grid(t, "U", spec);
  AvGrid *l = av_table(t, "L", labels, n, labels, n);
  AvArray *order = av_array(t, "order", equations, n);
  AvGrid *vectors = av_table(t, "vectors", labels, n, ((const char *[]){"b", "Pb", "y", "x"}), 4);
  for (int i = 0; i < n; i++) {
    av_grid_set_real(vectors, i, 0, av_at_real(av_get(input, "b"), i));
  }
  if (decompose(u, l, order, t)) {
    solve(u, l, order, vectors);
  }
}

ALGOVIZ_TOPIC("mathematics/lu-decomposition", run);

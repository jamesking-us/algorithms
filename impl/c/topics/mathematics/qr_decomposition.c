// QR decomposition by Gram-Schmidt: factor A into Q, whose columns are orthonormal, times an upper triangle R.
//
// Take the columns of A in order. Scale the first to length 1: that is q1, and its old length is r11.
// Subtract from every later column its component along q1, recording the amounts in the first row of R.
// What is left of the second column is perpendicular to q1; scale it to length 1 for q2, and so on. This
// is the modified form, which removes each q from the remaining columns as soon as it is known, and loses
// less orthogonality to rounding than the classical form, which projects each column onto all earlier q
// at once.
#include <math.h>
#include <stdbool.h>

#include "algoviz/topic.h"

static const double EPSILON = 1e-9;  // a column shorter than this, once the earlier directions are removed, counts as zero

// The square root by Newton's iteration.
//
// Written out, with a fixed number of steps, so that all four languages of this site compute
// exactly the same digits. In your own code, call the library's sqrt.
static double square_root(double value) {
  if (value <= 0.0) return 0.0;
  double root = (value + 1.0) / 2.0;  // never below the true root
  for (int step = 0; step < 60; step++) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

// Draw column k of q as an arrow from the origin (only when the columns live in the plane).
static void show_column(AvPlane *plane, const AvGrid *q, int k, const char *state) {
  if (plane != NULL) {
    av_plane_path(plane, av_format("column %d", k + 1),
                  ((double[]){0.0, 0.0, av_grid_real_value(q, 0, k), av_grid_real_value(q, 1, k)}), 2, false, state);
  }
}

// Factor in place: q holds A on entry and Q on return, and r receives R.
//
// Return false if the columns are linearly dependent, so that some column has nothing left once the
// directions before it are removed.
static bool gram_schmidt(AvGrid *q, AvGrid *r, AvPlane *plane, AvTracer *t) {
  const int m = av_grid_rows(q);
  const int n = av_grid_cols(q);
  for (int k = 0; k < n; k++) {
    // The length of what is left of column k.
    double total = 0.0;
    for (int i = 0; i < m; i++) {
      const double entry = av_grid_get_real(q, i, k);
      total += entry * entry;
    }
    const double length = square_root(total);
    av_grid_set_real(r, k, k, length);
    if (length < EPSILON) {
      av_grid_mark(r, k, k, "rejected");
      av_notef(t, "Column %d is a combination of the columns before it: nothing is left to scale", k + 1);
      return false;
    }
    for (int i = 0; i < m; i++) {
      const double entry = av_grid_get_real(q, i, k);
      av_grid_set_real(q, i, k, entry / length);
    }
    for (int i = 0; i < m; i++) {
      av_grid_mark(q, i, k, "done");
    }
    show_column(plane, q, k, "done");
    // Remove the direction q_k from every later column, recording how much of it each had.
    for (int j = k + 1; j < n; j++) {
      double dot = 0.0;
      for (int i = 0; i < m; i++) {
        const double unit = av_grid_real_value(q, i, k);
        const double entry = av_grid_get_real(q, i, j);
        dot += unit * entry;
      }
      av_grid_set_real(r, k, j, dot);
      for (int i = 0; i < m; i++) {
        const double unit = av_grid_real_value(q, i, k);
        const double entry = av_grid_real_value(q, i, j);
        av_grid_set_real(q, i, j, entry - dot * unit);
      }
      show_column(plane, q, j, "active");
    }
  }
  return true;
}

// Fill product with QᵀQ, which is the identity when the columns of Q are orthonormal; return the largest
// distance of any entry from the identity's.
static double check_orthonormal(const AvGrid *q, AvGrid *product) {
  const int m = av_grid_rows(q);
  const int n = av_grid_cols(q);
  double worst = 0.0;
  for (int a = 0; a < n; a++) {
    for (int b = 0; b < n; b++) {
      double dot = 0.0;
      for (int i = 0; i < m; i++) {
        dot += av_grid_real_value(q, i, a) * av_grid_real_value(q, i, b);
      }
      av_grid_set_real(product, a, b, dot);
      const double expected = a == b ? 1.0 : 0.0;
      const double error = fabs(dot - expected);
      if (worst < error) {
        worst = error;
      }
    }
  }
  return worst;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Orthonormal");
  const AvJson *matrix = av_get(input, "matrix");
  const int m = av_len(matrix);
  const int n = av_len(av_at(matrix, 0));
  const char **columns = AV_NEW(const char *, n);
  AvJson *row_list = av_json_array();
  AvJson *column_list = av_json_array();
  for (int i = 0; i < m; i++) {
    av_json_push(row_list, av_str(av_format("%d", i + 1)));
  }
  for (int j = 0; j < n; j++) {
    columns[j] = av_format("%d", j + 1);
    av_json_push(column_list, av_str(columns[j]));
  }
  AvJson *spec = av_json_object();
  av_json_put(spec, "values", av_json(matrix));
  av_json_put(spec, "row_labels", av_json(row_list));
  av_json_put(spec, "col_labels", av_json(column_list));
  av_grid(t, "A", spec);
  AvGrid *q = av_grid(t, "Q", spec);
  AvGrid *r = av_table(t, "R", columns, n, columns, n);
  for (int i = 0; i < n; i++) {
    for (int j = 0; j < i; j++) {
      av_grid_set_real(r, i, j, 0.0);  // R is upper triangular: nothing below the diagonal
    }
  }
  AvPlane *plane = NULL;
  if (m == 2 && av_has(input, "plane")) {
    plane = av_plane(t, "columns", av_get(input, "plane"));
    for (int j = 0; j < n; j++) {
      av_plane_path(plane, av_format("A column %d", j + 1),
                    ((double[]){0.0, 0.0, av_at_real(av_at(matrix, 0), j), av_at_real(av_at(matrix, 1), j)}), 2, false,
                    NULL);
      show_column(plane, q, j, "active");
    }
  }
  if (gram_schmidt(q, r, plane, t)) {
    AvGrid *product = av_table(t, "QᵀQ", columns, n, columns, n);
    const double worst = check_orthonormal(q, product);
    av_set(t, "largest error in QᵀQ", av_real(worst));
    av_note(t, "QᵀQ is the identity: the columns of Q are orthonormal, and A = QR");
  }
}

ALGOVIZ_TOPIC("mathematics/qr-decomposition", run);

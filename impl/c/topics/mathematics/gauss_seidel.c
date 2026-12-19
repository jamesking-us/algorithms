// Jacobi and Gauss-Seidel iteration: solve Ax = b by solving each equation for its own unknown, over and over.
//
// Equation i gives x_i = (b_i − Σ_(j≠i) a_ij·x_j) / a_ii. Jacobi computes every new x_i from the previous
// sweep's values; Gauss-Seidel uses each new value as soon as it has it, so later equations in the same
// sweep already see it. Both converge when the matrix is strictly diagonally dominant, and Gauss-Seidel
// also whenever it is symmetric positive definite; Gauss-Seidel is usually about twice as fast.
#include <math.h>
#include <stdbool.h>

#include "algoviz/topic.h"

enum { JACOBI = 0, GAUSS_SEIDEL = 1 };  // the columns of the table of unknowns
static const char *const NAMES[2] = {"Jacobi", "Gauss-Seidel"};

// An n×n matrix, row-major: a[i * n + j].
typedef struct {
  const double *a;
  const double *b;
  int n;
} System;

// The largest |b_i − (Ax)_i|: how far x is from satisfying the worst of the equations.
static double residual(const System *s, const double *x) {
  double worst = 0.0;
  for (int i = 0; i < s->n; i++) {
    double total = s->b[i];
    for (int j = 0; j < s->n; j++) {
      total -= s->a[i * s->n + j] * x[j];
    }
    const double size = fabs(total);
    if (worst < size) {
      worst = size;
    }
  }
  return worst;
}

// One Jacobi sweep: every new value is computed from the old ones, and only then are they all written.
static double *jacobi_sweep(const System *s, AvGrid *x) {
  const int n = s->n;
  double *next = AV_NEW(double, n);
  for (int i = 0; i < n; i++) {
    double total = s->b[i];
    for (int j = 0; j < n; j++) {
      if (j != i) {
        const double known = av_grid_get_real(x, j, JACOBI);  // last sweep's value, even if x_j has a new one already
        total -= s->a[i * n + j] * known;
      }
    }
    next[i] = total / s->a[i * n + i];
  }
  for (int i = 0; i < n; i++) {
    av_grid_set_real(x, i, JACOBI, next[i]);
  }
  return next;
}

// One Gauss-Seidel sweep: each new value is written at once, and the equations after it use it.
static double *gauss_seidel_sweep(const System *s, AvGrid *x, AvPlane *plane) {
  const int n = s->n;
  double *next = AV_NEW(double, n);
  for (int i = 0; i < n; i++) {
    double total = s->b[i];
    for (int j = 0; j < n; j++) {
      if (j != i) {
        const double known = av_grid_get_real(x, j, GAUSS_SEIDEL);  // the newest value of x_j
        total -= s->a[i * n + j] * known;
      }
    }
    next[i] = total / s->a[i * n + i];
    av_grid_set_real(x, i, GAUSS_SEIDEL, next[i]);
    if (plane != NULL) {  // one unknown changes at a time: a step parallel to an axis
      av_plane_extend(plane, "Gauss-Seidel", av_grid_real_value(x, 0, GAUSS_SEIDEL),
                      av_grid_real_value(x, 1, GAUSS_SEIDEL));
    }
  }
  return next;
}

// Run both methods side by side from the values in x, until each satisfies every equation to within
// tolerance or max_iterations sweeps have been made. Put the sweeps each needed in sweeps, or −1 if it did
// not converge.
static void iterate(const System *s, AvGrid *x, AvPlot *chart, AvPlane *plane, double tolerance, int max_iterations,
                    AvTracer *t, int sweeps[2]) {
  const int n = s->n;
  double *values[2];
  for (int method = JACOBI; method <= GAUSS_SEIDEL; method++) {
    values[method] = AV_NEW(double, n);
    for (int i = 0; i < n; i++) {
      values[method][i] = av_grid_real_value(x, i, method);
    }
  }
  bool running[2] = {true, true};
  sweeps[0] = -1;
  sweeps[1] = -1;
  for (int method = JACOBI; method <= GAUSS_SEIDEL; method++) {
    av_plot_add(chart, NAMES[method], 0, residual(s, values[method]));
  }
  for (int k = 1; k <= max_iterations; k++) {
    av_set(t, "iteration", av_int(k));
    for (int method = JACOBI; method <= GAUSS_SEIDEL; method++) {
      if (!running[method]) {
        continue;
      }
      if (method == JACOBI) {
        values[method] = jacobi_sweep(s, x);
        if (plane != NULL) {  // every unknown changes at once: a diagonal step
          av_plane_extend(plane, "Jacobi", values[method][0], values[method][1]);
        }
      } else {
        values[method] = gauss_seidel_sweep(s, x, plane);
      }
      const double error = residual(s, values[method]);
      av_plot_add(chart, NAMES[method], k, error);
      if (error <= tolerance) {
        running[method] = false;
        sweeps[method] = k;
        for (int i = 0; i < n; i++) {
          av_grid_mark(x, i, method, "done");
        }
        av_notef(t, "%s satisfies every equation to within the tolerance after %d sweeps", NAMES[method], k);
      }
    }
    if (!running[JACOBI] && !running[GAUSS_SEIDEL]) {
      return;
    }
  }
  for (int method = JACOBI; method <= GAUSS_SEIDEL; method++) {
    if (running[method]) {
      for (int i = 0; i < n; i++) {
        av_grid_mark(x, i, method, "rejected");
      }
      av_notef(t, "%s has not converged after %d sweeps", NAMES[method], max_iterations);
    }
  }
}

// The two ends, at the edges of the plane, of the line a·x + b·y = rhs that equation row describes: x0, y0, x1, y1.
static double *equation_line(const double *row, double rhs, const AvPlane *plane) {
  double *line = AV_NEW(double, 4);
  if (fabs(row[1]) >= fabs(row[0])) {
    line[0] = av_plane_x_min(plane);
    line[1] = (rhs - row[0] * av_plane_x_min(plane)) / row[1];
    line[2] = av_plane_x_max(plane);
    line[3] = (rhs - row[0] * av_plane_x_max(plane)) / row[1];
    return line;
  }
  line[0] = (rhs - row[1] * av_plane_y_min(plane)) / row[0];
  line[1] = av_plane_y_min(plane);
  line[2] = (rhs - row[1] * av_plane_y_max(plane)) / row[0];
  line[3] = av_plane_y_max(plane);
  return line;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *matrix = av_get(input, "matrix");
  const int n = av_len(av_get(input, "b"));
  double *a = AV_NEW(double, n * n);
  double *b = AV_NEW(double, n);
  AvJson *rows = av_json_array();
  const char **unknowns = AV_NEW(const char *, n);
  AvJson *row_labels = av_json_array();
  AvJson *col_labels = av_json_array();
  for (int i = 0; i < n; i++) {
    AvJson *augmented = av_json_array();
    for (int j = 0; j < n; j++) {
      a[i * n + j] = av_at_real(av_at(matrix, i), j);
      av_json_push(augmented, av_json(av_at(av_at(matrix, i), j)));
    }
    av_json_push(augmented, av_json(av_at(av_get(input, "b"), i)));
    b[i] = av_at_real(av_get(input, "b"), i);
    av_json_push(rows, av_json(augmented));
    unknowns[i] = av_format("x%d", i + 1);
    av_json_push(row_labels, av_str(av_format("%d", i + 1)));
    av_json_push(col_labels, av_str(av_format("x%d", i + 1)));
  }
  av_json_push(col_labels, av_str("b"));
  AvJson *spec = av_json_object();
  av_json_put(spec, "values", av_json(rows));
  av_json_put(spec, "row_labels", av_json(row_labels));
  av_json_put(spec, "col_labels", av_json(col_labels));
  av_grid(t, "equations", spec);
  const System system = {a, b, n};
  AvGrid *x = av_table(t, "x", unknowns, n, NAMES, 2);
  AvPlot *chart = av_plot(t, "residual", NAMES, 2, "sweep", "largest residual");
  const AvJson *start = av_get(input, "start");
  AvPlane *plane = NULL;
  if (n == 2 && av_has(input, "plane")) {
    av_legend(t, "frontier", "Jacobi");
    av_legend(t, "path", "Gauss-Seidel");
    plane = av_plane(t, "iterates", av_get(input, "plane"));
    for (int i = 0; i < n; i++) {
      av_plane_path(plane, av_format("equation %d", i + 1), equation_line(&a[i * n], b[i], plane), 2, false, NULL);
    }
    av_plane_path(plane, "Jacobi", ((double[]){av_at_real(start, 0), av_at_real(start, 1)}), 1, false, "frontier");
    av_plane_path(plane, "Gauss-Seidel", ((double[]){av_at_real(start, 0), av_at_real(start, 1)}), 1, false, "path");
  }
  for (int i = 0; i < n; i++) {
    for (int method = JACOBI; method <= GAUSS_SEIDEL; method++) {
      av_grid_set_real(x, i, method, av_at_real(start, i));
    }
  }
  int sweeps[2];
  iterate(&system, x, chart, plane, av_get_real(input, "tolerance"), (int)av_get_int(input, "max_iterations"), t,
          sweeps);
}

ALGOVIZ_TOPIC("mathematics/gauss-seidel", run);

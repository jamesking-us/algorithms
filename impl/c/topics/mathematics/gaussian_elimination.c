// Gaussian elimination: solve a system of linear equations by clearing one column at a time, in whole numbers.
#include "algoviz/topic.h"

// Exchange two equations. The system keeps the same solutions.
static void swap_rows(AvGrid *m, int a, int b) {
  for (int j = 0; j < av_grid_cols(m); j++) {
    const int upper = av_grid_value(m, a, j);
    const int lower = av_grid_value(m, b, j);
    av_grid_set(m, a, j, lower);
    av_grid_set(m, b, j, upper);
  }
}

static int64_t abs64(int64_t x) { return x < 0 ? -x : x; }

// The fraction in lowest terms, such as -3/2, or as a whole number when the denominator is 1.
static const char *fraction_text(int64_t numerator, int64_t denominator) {
  int64_t a = abs64(numerator), b = abs64(denominator);
  while (b != 0) {
    const int64_t rest = a % b;
    a = b;
    b = rest;
  }
  const int64_t sign = (numerator < 0) != (denominator < 0) ? -1 : 1;
  const int64_t top = sign * (abs64(numerator) / a), bottom = abs64(denominator) / a;
  return bottom == 1 ? av_format("%lld", (long long)top) : av_format("%lld/%lld", (long long)top, (long long)bottom);
}

// Solve n equations in n unknowns. Row i of m holds the coefficients of equation i, then its right-hand side.
//
// Return the unknowns as fractions in lowest terms, or NULL if the equations do not have exactly one
// solution. Every step stays in whole numbers (Bareiss's form of elimination), so nothing is rounded.
static const char **solve(AvGrid *m, const char **names, AvTracer *t) {
  const int n = av_grid_rows(m);
  int64_t previous = 1;  // the pivot of the step before; every entry a step computes is divisible by it
  for (int k = 0; k < n; k++) {
    // Partial pivoting: of the entries in column k on or below the diagonal, take the largest in size.
    int pivot_row = k;
    int largest = abs(av_grid_get(m, k, k));
    for (int i = k + 1; i < n; i++) {
      const int size = abs(av_grid_get(m, i, k));
      if (size > largest) {
        pivot_row = i;
        largest = size;
      }
    }
    if (largest == 0) {
      for (int i = k; i < n; i++) {
        av_grid_mark(m, i, k, "rejected");
      }
      av_notef(t, "No equation is left to fix %s: the system does not have exactly one solution", names[k]);
      return NULL;
    }
    if (pivot_row != k) {
      av_notef(t, "Swap rows %d and %d to bring %d onto the diagonal", k + 1, pivot_row + 1, av_grid_value(m, pivot_row, k));
      swap_rows(m, k, pivot_row);
    }
    av_grid_mark(m, k, k, "pivot");
    const int64_t pivot = av_grid_value(m, k, k);

    // Clear column k below the pivot: pivot times the row, minus the row's own entry times the pivot row.
    for (int i = k + 1; i < n; i++) {
      const int64_t factor = av_grid_get(m, i, k);
      for (int j = k + 1; j <= n; j++) {
        const int64_t above = av_grid_get(m, k, j);
        const int64_t here = av_grid_get(m, i, j);
        av_grid_set(m, i, j, (int)((pivot * here - factor * above) / previous));  // the division leaves no remainder
      }
      av_grid_set(m, i, k, 0);
    }
    previous = pivot;
  }

  // Back-substitution, last equation first. The last pivot is a common denominator for every unknown.
  const int64_t common = av_grid_value(m, n - 1, n - 1);
  int64_t *numerators = AV_NEW(int64_t, n);  // unknown i is numerators[i] / common
  const char **solution = AV_NEW(const char *, n);
  for (int i = n - 1; i >= 0; i--) {
    int64_t total = common * av_grid_get(m, i, n);
    for (int j = i + 1; j < n; j++) {
      total -= av_grid_get(m, i, j) * numerators[j];  // move the unknowns already found to the right-hand side
    }
    numerators[i] = total / av_grid_get(m, i, i);  // again without remainder
    av_grid_mark(m, i, i, "done");
    solution[i] = fraction_text(numerators[i], common);
    av_set(t, names[i], av_str(solution[i]));
  }
  return solution;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *system = av_get(input, "system");
  AvGrid *m = av_grid(t, "matrix", system);
  const char **names = av_as_strs(av_get(system, "col_labels"));
  solve(m, names, t);
}

ALGOVIZ_TOPIC("mathematics/gaussian-elimination", run);

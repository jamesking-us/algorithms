// Matrix-chain multiplication: the order of multiplying a chain of matrices that costs least.
#include "algoviz/topic.h"

// Mark the subchains that the best order multiplies, and write that order with brackets.
static const char *parenthesize(AvGrid *dp, const int *split, int n, const char *const *names, int i, int j) {
  if (i == j) {
    return names[i];
  }
  av_grid_mark(dp, i, j, "path");
  const int k = split[i * n + j];
  const char *left = parenthesize(dp, split, n, names, i, k);
  const char *right = parenthesize(dp, split, n, names, k + 1, j);
  return av_format("(%s %s)", left, right);
}

// Matrix k (counting from 0) has dims[k] rows and dims[k + 1] columns.
//
// Return the fewest scalar multiplications that multiply the whole chain, and write an order
// that achieves it, with brackets, to *order.
static int matrix_chain(const int *dims, int count, AvTracer *t, const char **order) {
  const int n = count - 1;
  const char **names = AV_NEW(const char *, n);
  const char **row_labels = AV_NEW(const char *, n);
  for (int k = 0; k < n; k++) {
    names[k] = av_format("%c", (char)('A' + k));  // the matrices are called A, B, C, ...
    row_labels[k] = av_format("%s %dx%d", names[k], dims[k], dims[k + 1]);
  }
  AvGrid *dp = av_table(t, "dp", row_labels, n, names, n);  // dp[i][j]: the cheapest way to multiply matrices i..j
  // Where that cheapest way makes its last multiplication: split[i * n + j].
  int *split = AV_NEW(int, n * n);
  for (int i = 0; i < n; i++) {
    av_grid_set(dp, i, i, 0);  // a single matrix needs no multiplication
  }

  for (int length = 2; length <= n; length++) {
    av_set(t, "chain length", av_int(length));
    for (int i = 0; i + length <= n; i++) {
      const int j = i + length - 1;
      int best = -1;
      for (int k = i; k < j; k++) {
        int left = av_grid_get(dp, i, k);
        int right = av_grid_get(dp, k + 1, j);
        int cost = left + right + dims[i] * dims[k + 1] * dims[j + 1];
        if (best == -1 || cost < best) {
          best = cost;
          split[i * n + j] = k;
        }
      }
      av_grid_set(dp, i, j, best);
    }
  }
  const int cheapest = av_grid_value(dp, 0, n - 1);
  av_set(t, "cost", av_int(cheapest));
  *order = parenthesize(dp, split, n, names, 0, n - 1);
  av_set(t, "order", av_str(*order));
  return cheapest;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *dims = av_get(input, "dims");
  const char *order;
  matrix_chain(av_as_ints(dims), av_len(dims), t, &order);
}

ALGOVIZ_TOPIC("dynamic-programming/matrix-chain-multiplication", run);

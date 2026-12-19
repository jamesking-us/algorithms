// Pascal's triangle: each row of binomial coefficients is built from the row above, every entry the sum of the two above it.
#include "algoviz/topic.h"

static const char **numbered(int count) {
  const char **labels = AV_NEW(const char *, count);
  for (int k = 0; k < count; k++) {
    labels[k] = av_format("%d", k);
  }
  return labels;
}

// Fill a table with rows 0 to rows - 1 of the triangle: row n, column k holds C(n, k), the ways to choose k of n.
// rows must be at most 32, so that every entry is below 2^31.
static AvGrid *build(int rows, AvTracer *t) {
  const char **labels = numbered(rows);
  AvGrid *triangle = av_table(t, "triangle", labels, rows, labels, rows);
  for (int n = 0; n < rows; n++) {
    av_grid_set(triangle, n, 0, 1);  // one way to choose nothing
    for (int k = 1; k < n; k++) {
      // Choose k of n: either the last item is left out (k of the n - 1 others) or it is taken (k - 1 of them).
      const int left = av_grid_get(triangle, n - 1, k - 1);
      const int right = av_grid_get(triangle, n - 1, k);
      av_grid_set(triangle, n, k, left + right);
    }
    if (n > 0) {
      av_grid_set(triangle, n, n, 1);  // one way to choose everything
    }
  }
  return triangle;
}

// Add up each row into a table beside the triangle: row n sums to 2^n.
static int *row_sums(AvGrid *triangle, AvTracer *t) {
  const int rows = av_grid_rows(triangle);
  AvGrid *sums = av_table(t, "row sums", numbered(rows), rows, ((const char *[]){"sum"}), 1);
  int *totals = AV_NEW(int, rows);
  for (int n = 0; n < rows; n++) {
    int total = 0;
    for (int k = 0; k <= n; k++) {
      total += av_grid_get(triangle, n, k);
    }
    av_grid_set(sums, n, 0, total);
    totals[n] = total;
  }
  av_notef(t, "Every row sums to a power of two: row %d gives %d, the number of subsets of %d things", rows - 1,
           totals[rows - 1], rows - 1);
  return totals;
}

// Add column `column` from its first entry down to row `last`; the total is the entry below and to the right.
static int hockey_stick(AvGrid *triangle, int column, int last, AvTracer *t) {
  int total = 0;
  for (int n = column; n <= last; n++) {
    av_grid_mark(triangle, n, column, "path");
    total += av_grid_get(triangle, n, column);
    av_set(t, "total", av_int(total));
  }
  av_grid_mark(triangle, last + 1, column + 1, "target");
  const int below = av_grid_get(triangle, last + 1, column + 1);
  av_notef(t, "C(%d, %d) + … + C(%d, %d) = %d = C(%d, %d): the hockey stick", column, column, last, column, total,
           last + 1, column + 1);
  return below;
}

// Add the entries on each shallow diagonal, n + k = d, going up and to the right: the totals are Fibonacci numbers.
static int *shallow_diagonals(AvGrid *triangle, AvTracer *t) {
  const int rows = av_grid_rows(triangle);
  AvGrid *sums = av_table(t, "diagonal sums", numbered(rows), rows, ((const char *[]){"sum"}), 1);
  int *totals = AV_NEW(int, rows);
  for (int d = 0; d < rows; d++) {
    int total = 0;
    for (int k = 0; k <= d / 2; k++) {  // row d - k, column k: below the end of the row while k <= d - k
      av_grid_mark(triangle, d - k, k, "active");
      total += av_grid_get(triangle, d - k, k);
    }
    av_grid_set(sums, d, 0, total);
    totals[d] = total;
    for (int k = 0; k <= d / 2; k++) {
      av_grid_mark(triangle, d - k, k, "idle");
    }
  }
  const char *listed = "";
  for (int i = 0; i < rows; i++) {
    listed = av_format("%s%s%d", listed, i > 0 ? ", " : "", totals[i]);
  }
  av_notef(t, "Each diagonal sum is the sum of the two before it: %s", listed);
  return totals;
}

// Mark the odd entries. Taken modulo 2, the triangle draws Sierpiński's triangle.
static int odd_entries(AvGrid *triangle, AvTracer *t) {
  int count = 0;
  for (int n = 0; n < av_grid_rows(triangle); n++) {
    for (int k = 0; k <= n; k++) {
      if (av_grid_value(triangle, n, k) % 2 == 1) {  // every entry was just written: look without reading it again
        av_grid_mark(triangle, n, k, "done");
        count++;
      }
    }
  }
  av_notef(t, "%d of the entries are odd: modulo 2, each row is the one above added to itself shifted by one", count);
  return count;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGrid *triangle = build((int)av_get_int(input, "rows"), t);
  const char *show = av_get_str(input, "show");
  if (strcmp(show, "row-sums") == 0) {
    row_sums(triangle, t);
  } else if (strcmp(show, "hockey-stick") == 0) {
    hockey_stick(triangle, (int)av_get_int(input, "column"), (int)av_get_int(input, "last"), t);
  } else if (strcmp(show, "diagonals") == 0) {
    shallow_diagonals(triangle, t);
  } else {
    odd_entries(triangle, t);
  }
}

ALGOVIZ_TOPIC("mathematics/pascals-triangle", run);

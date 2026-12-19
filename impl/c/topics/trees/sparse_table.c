// A sparse table: the minimum of every block whose length is a power of two, so that the minimum of any range is one comparison of two overlapping blocks.
#include "algoviz/topic.h"

typedef struct {
  int k;
  int i;
} Cell;

static const char **row_labels(int levels) {
  const char **rows = AV_NEW(const char *, levels);
  for (int k = 0; k < levels; ++k) {
    rows[k] = av_format("len %d", 1 << k);
  }
  return rows;
}

static const char **column_labels(int n) {
  const char **cols = AV_NEW(const char *, n);
  for (int i = 0; i < n; ++i) {
    cols[i] = av_format("%d", i);
  }
  return cols;
}

// Range-minimum queries over a fixed array of integers, each answered in O(1).
//
// sparse[k][i] is the minimum of the 2^k values that start at i: values[i .. i + 2^k - 1].
// log[m] is the largest k with 2^k <= m. A range of length m is covered exactly by two
// blocks of length 2^log[m]: one that starts at its left end and one that ends at its
// right end. They may overlap, which does not matter for a minimum.
typedef struct {
  AvTracer *t;
  int n;
  AvArray *values;
  AvArray *log;
  int levels;
  AvGrid *sparse;
  AV_VEC(Cell) marked;  // cells the last query marked
} SparseTable;

// log[1] = 0, and halving a length takes one off its logarithm: log[m] = log[m / 2] + 1.
// Returns the number of rows the table needs: one for each block length 1, 2, 4, ... up to n.
static int build_log(SparseTable *table) {
  av_array_mark(table->log, 0, "rejected");  // no range has length 0
  av_note(table->t, "The log table: log[m] is the largest k with 2^k <= m");
  for (int m = 2; m <= table->n; ++m) {
    int half = av_array_get(table->log, m / 2);
    av_array_set(table->log, m, half + 1);
  }
  return av_array_peek(table->log, table->n) + 1;
}

// Row 0 is the values. Each block of row k is two neighbouring blocks of row k - 1.
static void build_table(SparseTable *table) {
  av_note(table->t, "Row len 1: a block of one value is its own minimum");
  for (int i = 0; i < table->n; ++i) {
    int value = av_array_get(table->values, i);
    av_grid_set(table->sparse, 0, i, value);
  }
  for (int k = 1; k < table->levels; ++k) {
    int width = 1 << k;
    int half = width / 2;
    av_notef(table->t, "Row len %d: the smaller of two blocks of length %d from the row above", width, half);
    for (int i = 0; i + width <= table->n; ++i) {
      av_array_range(table->values, "block", i, i + width - 1);
      int left = av_grid_get(table->sparse, k - 1, i);
      int right = av_grid_get(table->sparse, k - 1, i + half);
      av_grid_set(table->sparse, k, i, left < right ? left : right);
    }
  }
  av_array_range(table->values, "block", 0, -1);
}

static SparseTable sparse_table_new(AvTracer *t, const int *values, int n) {
  SparseTable table = {t, n, NULL, NULL, 0, NULL, {0}};
  table.values = av_array(t, "values", values, n);
  table.log = av_array(t, "log", AV_NEW(int, n + 1), n + 1);
  table.levels = build_log(&table);
  table.sparse = av_table(t, "sparse", row_labels(table.levels), table.levels, column_labels(n), n);
  av_legend(t, "path", "Block used");
  build_table(&table);
  return table;
}

static void mark(SparseTable *table, int k, int i) {
  av_grid_mark(table->sparse, k, i, "path");
  av_push(&table->marked, (Cell){k, i});
}

// Remove the marks the previous query left on the table.
static void clear_marks(SparseTable *table) {
  for (int m = 0; m < table->marked.len; m++) {
    av_grid_mark(table->sparse, table->marked.items[m].k, table->marked.items[m].i, "idle");
  }
  table->marked.len = 0;
}

// The minimum of values[lo..hi], both ends included: two table reads, whatever the length.
static int range_min(SparseTable *table, int lo, int hi) {
  clear_marks(table);
  int length = hi - lo + 1;
  av_array_range(table->values, "query", lo, hi);
  int k = av_array_get(table->log, length);
  int width = 1 << k;
  av_notef(table->t, "Length %d: log[%d] = %d, so two blocks of length %d, one from %d and one ending at %d", length,
           length, k, width, lo, hi);
  av_array_range(table->values, "left", lo, lo + width - 1);
  av_array_range(table->values, "right", hi - width + 1, hi);
  int left = av_grid_get(table->sparse, k, lo);
  mark(table, k, lo);
  int right = av_grid_get(table->sparse, k, hi - width + 1);
  mark(table, k, hi - width + 1);
  int smallest = left < right ? left : right;
  av_set(table->t, "min", av_int(smallest));
  return smallest;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *values = av_get(input, "values");
  SparseTable table = sparse_table_new(t, av_as_ints(values), av_len(values));
  const AvJson *queries = av_get(input, "queries");
  for (int q = 0; q < av_len(queries); q++) {
    range_min(&table, (int)av_at_int(av_at(queries, q), 0), (int)av_at_int(av_at(queries, q), 1));
  }
}

ALGOVIZ_TOPIC("trees/sparse-table", run);

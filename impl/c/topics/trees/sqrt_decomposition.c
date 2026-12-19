// Square-root decomposition: cut an array into blocks of about sqrt(n) values and keep each block's sum, so that a range sum reads O(sqrt n) numbers.
#include "algoviz/topic.h"

// Range sums with point updates over blocks of `size` values.
//
// Block k covers values[k * size .. (k + 1) * size - 1] (the last block may be shorter) and
// blocks[k] is their sum. `size` is the smallest number whose square is at least n.
typedef struct {
  AvTracer *t;
  int n;
  int size;
  int count;
  AvArray *values;
  AvArray *blocks;
  AvInts marked;  // blocks the last operation marked
} SqrtDecomposition;

static int block_size(int n) {
  int size = 1;
  while (size * size < n) ++size;
  return size;
}

// The first position of block k.
static int block_lo(const SqrtDecomposition *sd, int k) { return k * sd->size; }

// The last position of block k.
static int block_hi(const SqrtDecomposition *sd, int k) {
  int end = (k + 1) * sd->size < sd->n ? (k + 1) * sd->size : sd->n;
  return end - 1;
}

static void mark(SqrtDecomposition *sd, int k, const char *state) {
  av_array_mark(sd->blocks, k, state);
  av_push(&sd->marked, k);
}

static void clear_marks(SqrtDecomposition *sd) {
  for (int m = 0; m < sd->marked.len; m++) {
    av_array_mark(sd->blocks, sd->marked.items[m], "idle");
  }
  sd->marked.len = 0;
}

// Each block's sum, one block at a time.
static void build(SqrtDecomposition *sd) {
  av_notef(sd->t, "Cut %d values into blocks of %d, and add up each block", sd->n, sd->size);
  for (int k = 0; k < sd->count; ++k) {
    int lo = block_lo(sd, k);
    int hi = block_hi(sd, k);
    av_array_range(sd->values, "block", lo, hi);
    int total = 0;
    for (int i = lo; i <= hi; ++i) {
      total += av_array_get(sd->values, i);
    }
    av_array_set(sd->blocks, k, total);
  }
  av_array_range(sd->values, "block", 0, -1);
}

static SqrtDecomposition sqrt_decomposition_new(AvTracer *t, const AvJson *values) {
  SqrtDecomposition sd = {t, av_len(values), 0, 0, NULL, NULL, {0}};
  sd.size = block_size(sd.n);
  sd.count = (sd.n + sd.size - 1) / sd.size;
  sd.values = av_array_json(t, "values", values);
  sd.blocks = av_array(t, "blocks", AV_NEW(int, sd.count), sd.count);
  av_set(t, "block size", av_int(sd.size));
  build(&sd);
  return sd;
}

// Part of block k is in the query: add up just those values.
static int add_values(SqrtDecomposition *sd, int k, int lo, int hi) {
  mark(sd, k, "active");
  av_array_range(sd->values, "block", lo, hi);
  int total = 0;
  for (int i = lo; i <= hi; ++i) {
    total += av_array_get(sd->values, i);
  }
  return total;
}

// The sum of values[lo..hi], both ends included.
static int range_sum(SqrtDecomposition *sd, int lo, int hi) {
  clear_marks(sd);
  av_array_range(sd->values, "query", lo, hi);
  int first = lo / sd->size;
  int last = hi / sd->size;
  int total = 0;
  if (first == last) {
    av_note(sd->t, "Both ends are in one block: add up the values one by one");
    total += add_values(sd, first, lo, hi);
  } else {
    total += add_values(sd, first, lo, block_hi(sd, first));
    for (int k = first + 1; k < last; ++k) {
      mark(sd, k, "path");  // a whole block inside the query: its sum is used as it is
      av_array_range(sd->values, "block", block_lo(sd, k), block_hi(sd, k));
      total += av_array_get(sd->blocks, k);
    }
    total += add_values(sd, last, block_lo(sd, last), hi);
  }
  av_array_range(sd->values, "block", 0, -1);
  av_set(sd->t, "sum", av_int(total));
  return total;
}

// Set values[index]: its block's sum changes by the difference.
static void update(SqrtDecomposition *sd, int index, int value) {
  clear_marks(sd);
  av_array_range(sd->values, "query", 0, -1);
  int old = av_array_get(sd->values, index);
  av_array_set(sd->values, index, value);
  int k = index / sd->size;
  mark(sd, k, "active");
  int block_sum = av_array_get(sd->blocks, k);
  av_array_set(sd->blocks, k, block_sum + value - old);
}

static void apply(SqrtDecomposition *sd, const AvJson *operation) {
  const char *name = av_at_str(operation, 0);
  if (strcmp(name, "range_sum") == 0) {
    range_sum(sd, (int)av_at_int(operation, 1), (int)av_at_int(operation, 2));
  } else if (strcmp(name, "update") == 0) {
    update(sd, (int)av_at_int(operation, 1), (int)av_at_int(operation, 2));
  }
}

static void run(const AvJson *input, AvTracer *t) {
  SqrtDecomposition sd = sqrt_decomposition_new(t, av_get(input, "values"));
  const AvJson *operations = av_get(input, "operations");
  for (int k = 0; k < av_len(operations); k++) {
    apply(&sd, av_at(operations, k));
  }
}

ALGOVIZ_TOPIC("trees/sqrt-decomposition", run);
